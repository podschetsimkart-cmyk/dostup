#!/usr/bin/env python3
"""Генерирует C-заголовок с матрицей QR-кода (чистый Python, без зависимостей).

Использование:
    python scripts/gen_qr_header.py <выходной .h> [текст] [имя]

По умолчанию кодирует https://t.me/stich_lab в массив kStichLabQr.
Кодировщик: байтовый режим, уровень коррекции M, версии 1-10,
выбор маски по штрафам из ISO/IEC 18004 (по мотивам Nayuki QR Code generator, MIT).
"""
import os
import sys

# Таблицы для уровня коррекции M, версии 1..10.
ECC_CODEWORDS_PER_BLOCK_M = [None, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26]
NUM_ERROR_CORRECTION_BLOCKS_M = [None, 1, 1, 1, 2, 2, 4, 4, 4, 5, 5]
ECC_FORMAT_BITS_M = 0  # M = 00


def num_raw_data_modules(ver):
    result = (16 * ver + 128) * ver + 64
    if ver >= 2:
        numalign = ver // 7 + 2
        result -= (25 * numalign - 10) * numalign - 55
        if ver >= 7:
            result -= 36
    return result


def num_data_codewords(ver):
    return num_raw_data_modules(ver) // 8 - ECC_CODEWORDS_PER_BLOCK_M[ver] * NUM_ERROR_CORRECTION_BLOCKS_M[ver]


def rs_multiply(x, y):
    z = 0
    for i in reversed(range(8)):
        z = (z << 1) ^ ((z >> 7) * 0x11D)
        z ^= ((y >> i) & 1) * x
    return z


def rs_divisor(degree):
    result = [0] * (degree - 1) + [1]
    root = 1
    for _ in range(degree):
        for j in range(degree):
            result[j] = rs_multiply(result[j], root)
            if j + 1 < degree:
                result[j] ^= result[j + 1]
        root = rs_multiply(root, 0x02)
    return result


def rs_remainder(data, divisor):
    result = [0] * len(divisor)
    for b in data:
        factor = b ^ result.pop(0)
        result.append(0)
        for i, coef in enumerate(divisor):
            result[i] ^= rs_multiply(coef, factor)
    return result


def alignment_positions(ver):
    if ver == 1:
        return []
    numalign = ver // 7 + 2
    step = (ver * 8 + numalign * 3 + 5) // (numalign * 4 - 4) * 2
    result = [ver * 4 + 10 - i * step for i in range(numalign - 1)] + [6]
    return list(reversed(result))


class Qr:
    def __init__(self, data: bytes):
        for ver in range(1, 11):
            cap_bits = num_data_codewords(ver) * 8
            need = 4 + (8 if ver <= 9 else 16) + len(data) * 8
            if need <= cap_bits:
                break
        else:
            raise ValueError("Слишком длинный текст для версий 1-10")
        self.ver = ver
        self.size = ver * 4 + 17
        bits = []

        def append(val, n):
            for i in reversed(range(n)):
                bits.append((val >> i) & 1)

        append(0b0100, 4)
        append(len(data), 8 if ver <= 9 else 16)
        for b in data:
            append(b, 8)
        cap_bits = num_data_codewords(ver) * 8
        append(0, min(4, cap_bits - len(bits)))
        append(0, (-len(bits)) % 8)
        pad = 0xEC
        while len(bits) < cap_bits:
            append(pad, 8)
            pad ^= 0xEC ^ 0x11
        codewords = [int("".join(map(str, bits[i:i + 8])), 2) for i in range(0, len(bits), 8)]
        all_cw = self._add_ecc_and_interleave(codewords)

        n = self.size
        self.modules = [[False] * n for _ in range(n)]
        self.isfunc = [[False] * n for _ in range(n)]
        self._draw_function_patterns()
        self._draw_codewords(all_cw)

        best_mask, min_penalty = 0, None
        for m in range(8):
            self._apply_mask(m)
            self._draw_format_bits(m)
            p = self._penalty()
            if min_penalty is None or p < min_penalty:
                best_mask, min_penalty = m, p
            self._apply_mask(m)
        self._apply_mask(best_mask)
        self._draw_format_bits(best_mask)
        self.mask = best_mask

    def _set_func(self, x, y, dark):
        self.modules[y][x] = dark
        self.isfunc[y][x] = True

    def _draw_function_patterns(self):
        n = self.size
        for i in range(n):
            self._set_func(6, i, i % 2 == 0)
            self._set_func(i, 6, i % 2 == 0)
        for cx, cy in ((3, 3), (n - 4, 3), (3, n - 4)):
            for dy in range(-4, 5):
                for dx in range(-4, 5):
                    xx, yy = cx + dx, cy + dy
                    if 0 <= xx < n and 0 <= yy < n:
                        dist = max(abs(dx), abs(dy))
                        self._set_func(xx, yy, dist not in (2, 4))
        pos = alignment_positions(self.ver)
        k = len(pos)
        for i in range(k):
            for j in range(k):
                if (i == 0 and j == 0) or (i == 0 and j == k - 1) or (i == k - 1 and j == 0):
                    continue
                for dy in range(-2, 3):
                    for dx in range(-2, 3):
                        self._set_func(pos[i] + dx, pos[j] + dy, max(abs(dx), abs(dy)) != 1)
        self._draw_format_bits(0)
        self._draw_version()

    def _draw_format_bits(self, mask):
        data = ECC_FORMAT_BITS_M << 3 | mask
        rem = data
        for _ in range(10):
            rem = (rem << 1) ^ ((rem >> 9) * 0x537)
        bits = (data << 10 | rem) ^ 0x5412
        n = self.size
        get = lambda i: ((bits >> i) & 1) != 0
        for i in range(0, 6):
            self._set_func(8, i, get(i))
        self._set_func(8, 7, get(6))
        self._set_func(8, 8, get(7))
        self._set_func(7, 8, get(8))
        for i in range(9, 15):
            self._set_func(14 - i, 8, get(i))
        for i in range(0, 8):
            self._set_func(n - 1 - i, 8, get(i))
        for i in range(8, 15):
            self._set_func(8, n - 15 + i, get(i))
        self._set_func(8, n - 8, True)

    def _draw_version(self):
        if self.ver < 7:
            return
        rem = self.ver
        for _ in range(12):
            rem = (rem << 1) ^ ((rem >> 11) * 0x1F25)
        bits = self.ver << 12 | rem
        n = self.size
        for i in range(18):
            bit = ((bits >> i) & 1) != 0
            a, b = n - 11 + i % 3, i // 3
            self._set_func(a, b, bit)
            self._set_func(b, a, bit)

    def _add_ecc_and_interleave(self, data):
        ver = self.ver
        numblocks = NUM_ERROR_CORRECTION_BLOCKS_M[ver]
        blockecclen = ECC_CODEWORDS_PER_BLOCK_M[ver]
        rawcodewords = num_raw_data_modules(ver) // 8
        numshortblocks = numblocks - rawcodewords % numblocks
        shortblocklen = rawcodewords // numblocks
        blocks = []
        divisor = rs_divisor(blockecclen)
        k = 0
        for i in range(numblocks):
            dat = data[k:k + shortblocklen - blockecclen + (0 if i < numshortblocks else 1)]
            k += len(dat)
            ecc = rs_remainder(dat, divisor)
            if i < numshortblocks:
                dat = dat + [0]
            blocks.append(dat + ecc)
        result = []
        for i in range(len(blocks[0])):
            for j, blk in enumerate(blocks):
                if i != shortblocklen - blockecclen or j >= numshortblocks:
                    result.append(blk[i])
        return result

    def _draw_codewords(self, data):
        n = self.size
        i = 0
        right = n - 1
        while right >= 1:
            if right == 6:
                right = 5
            for vert in range(n):
                for j in range(2):
                    x = right - j
                    upward = ((right + 1) & 2) == 0
                    y = (n - 1 - vert) if upward else vert
                    if not self.isfunc[y][x] and i < len(data) * 8:
                        self.modules[y][x] = ((data[i >> 3] >> (7 - (i & 7))) & 1) != 0
                        i += 1
            right -= 2

    def _apply_mask(self, mask):
        fns = [
            lambda x, y: (x + y) % 2,
            lambda x, y: y % 2,
            lambda x, y: x % 3,
            lambda x, y: (x + y) % 3,
            lambda x, y: (x // 3 + y // 2) % 2,
            lambda x, y: x * y % 2 + x * y % 3,
            lambda x, y: (x * y % 2 + x * y % 3) % 2,
            lambda x, y: ((x + y) % 2 + x * y % 3) % 2,
        ]
        f = fns[mask]
        n = self.size
        for y in range(n):
            for x in range(n):
                if not self.isfunc[y][x] and f(x, y) == 0:
                    self.modules[y][x] = not self.modules[y][x]

    def _penalty(self):
        n = self.size
        m = self.modules
        result = 0

        def finder_count(hist):
            nn = hist[1]
            core = nn > 0 and hist[2] == nn and hist[3] == nn * 3 and hist[4] == nn and hist[5] == nn
            return ((1 if core and hist[0] >= nn * 4 and hist[6] >= nn else 0)
                    + (1 if core and hist[6] >= nn * 4 and hist[0] >= nn else 0))

        def add_history(length, hist):
            if hist[0] == 0:
                length += n
            hist.pop()
            hist.insert(0, length)

        def terminate(color, length, hist):
            if color:
                add_history(length, hist)
                length = 0
            length += n
            add_history(length, hist)
            return finder_count(hist)

        for axis in range(2):
            for a in range(n):
                color = False
                run = 0
                hist = [0] * 7
                for b in range(n):
                    cell = m[a][b] if axis == 0 else m[b][a]
                    if cell == color:
                        run += 1
                        if run == 5:
                            result += 3
                        elif run > 5:
                            result += 1
                    else:
                        add_history(run, hist)
                        if not color:
                            result += finder_count(hist) * 40
                        color = cell
                        run = 1
                result += terminate(color, run, hist) * 40
        for y in range(n - 1):
            for x in range(n - 1):
                c = m[y][x]
                if c == m[y][x + 1] == m[y + 1][x] == m[y + 1][x + 1]:
                    result += 3
        dark = sum(1 for row in m for c in row if c)
        total = n * n
        k = (abs(dark * 20 - total * 10) + total - 1) // total - 1
        result += k * 10
        return result


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    out = sys.argv[1]
    text = sys.argv[2] if len(sys.argv) > 2 else "https://t.me/stich_lab"
    name = sys.argv[3] if len(sys.argv) > 3 else "kStichLabQr"
    qr = Qr(text.encode("utf-8"))
    n = qr.size
    lines = [
        "// Generated by scripts/gen_qr_header.py at build time. Do not edit.",
        "#pragma once",
        f"// QR version {qr.ver}, ECC M, mask {qr.mask}: {text}",
        f"static const char {name}Text[] = \"{text}\";",
        f"static const int {name}Size = {n};",
        f"static const unsigned char {name}[{n * n}] = {{",
    ]
    for y in range(n):
        lines.append("    " + ",".join("1" if qr.modules[y][x] else "0" for x in range(n)) + ",")
    lines.append("};")
    content = "\n".join(lines) + "\n"
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    old = None
    if os.path.exists(out):
        with open(out, "r", encoding="utf-8") as f:
            old = f.read()
    if old != content:
        with open(out, "w", encoding="utf-8", newline="\n") as f:
            f.write(content)
    return 0


if __name__ == "__main__":
    sys.exit(main())
