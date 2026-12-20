#pragma once
// Telegram channel @stich_lab: link + QR drawing helper (QR matrix is generated at build time
// by scripts/gen_qr_header.py into StichLabQr.h).
#include <d2d1.h>
#include <wrl/client.h>
#include <cmath>
#include "StichLabQr.h"

namespace stichlab {

inline constexpr const wchar_t* kChannelUrl = L"https://t.me/stich_lab";
inline constexpr const wchar_t* kSourceUrl = L"https://github.com/podschetsimkart-cmyk/dostup";

// Draws the QR code (dark modules on a white plate with a quiet zone) into the square [x, y, size].
// Coordinates are in render-target units; module size is snapped to whole device pixels when possible.
inline void drawQr(ID2D1RenderTarget* rt, float x, float y, float size, float pixelsPerUnit = 1.0f) {
    if (!rt || size <= 0.0f) return;
    const int n = kStichLabQrSize;
    const int quiet = 3;
    const int total = n + quiet * 2;
    const float sizePx = size * pixelsPerUnit;
    float modPx = std::floor(sizePx / float(total));
    if (modPx < 1.0f) modPx = sizePx / float(total);
    const float mod = modPx / pixelsPerUnit;
    const float plate = mod * float(total);
    const float ox = std::round((x + (size - plate) * 0.5f) * pixelsPerUnit) / pixelsPerUnit;
    const float oy = std::round((y + (size - plate) * 0.5f) * pixelsPerUnit) / pixelsPerUnit;

    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> white, black;
    rt->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f), &white);
    rt->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f), &black);
    if (!white || !black) return;
    const D2D1_ANTIALIAS_MODE oldMode = rt->GetAntialiasMode();
    rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
    rt->FillRectangle(D2D1::RectF(ox, oy, ox + plate, oy + plate), white.Get());
    const float qx = ox + mod * float(quiet), qy = oy + mod * float(quiet);
    for (int row = 0; row < n; ++row) {
        int col = 0;
        while (col < n) {
            if (!kStichLabQr[row * n + col]) { ++col; continue; }
            int end = col;
            while (end < n && kStichLabQr[row * n + end]) ++end;
            rt->FillRectangle(D2D1::RectF(qx + mod * float(col), qy + mod * float(row),
                                          qx + mod * float(end), qy + mod * float(row + 1)),
                              black.Get());
            col = end;
        }
    }
    rt->SetAntialiasMode(oldMode);
}

} // namespace stichlab
