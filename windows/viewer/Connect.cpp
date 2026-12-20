#include "Viewer.h"
#include "Tailnet.h"
#include "HttpClient.h"
#include "I18n.h"
#include "json/Json.h"
#include <windowsx.h>
#include <shellapi.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {
using Microsoft::WRL::ComPtr;

constexpr wchar_t kConnectClass[] = L"Dostup.Connect";
constexpr float kW = 440.0f, kH = 560.0f;
constexpr float kListTop = 82.0f, kListBottom = 404.0f, kRowH = 54.0f;
constexpr UINT kListMsg = WM_APP + 51, kProbeMsg = WM_APP + 52;
constexpr int kEditId = 501;

enum Probe { ProbeChecking = 0, ProbeYes = 1, ProbeNo = 2 };

struct Machine {
    std::wstring name, dns;
    int probe = ProbeChecking;
    bool last = false;
};

struct ListResult {
    unsigned gen = 0;
    std::vector<Machine> machines;
    std::wstring error;
};

struct ProbeResult {
    unsigned gen = 0;
    std::wstring dns;
    bool ok = false;
};

enum HotId { HotNone = -1, HotRefresh = -2, HotConnect = -3 };

struct ConnectState {
    HWND hwnd = nullptr, edit = nullptr;
    HFONT editFont = nullptr;
    HBRUSH editBrush = nullptr;
    ComPtr<ID2D1Factory> d2d;
    ComPtr<ID2D1HwndRenderTarget> rt;
    ComPtr<IDWriteFactory> dw;
    ComPtr<IDWriteTextFormat> fTitle, fText, fSemi, fSmall;
    UINT dpi = 96;
    bool dark = false;
    COLORREF bg{}, card{}, ink{}, muted{}, line{}, accent{}, good{}, hover{};
    std::vector<Machine> machines;
    std::wstring error;
    bool loading = true;
    unsigned gen = 0;
    int hot = HotNone;
    float scroll = 0.0f;
};
ConnectState* gC = nullptr;

D2D1_COLOR_F col(COLORREF c, float a = 1.0f) {
    return D2D1::ColorF(GetRValue(c) / 255.0f, GetGValue(c) / 255.0f, GetBValue(c) / 255.0f, a);
}

void initColors(ConnectState& s) {
    DWORD light = 1, sz = sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &sz);
    s.dark = !light;
    s.bg = s.dark ? RGB(32, 32, 35) : RGB(250, 250, 252);
    s.card = s.dark ? RGB(42, 42, 46) : RGB(255, 255, 255);
    s.ink = s.dark ? RGB(242, 242, 245) : RGB(24, 27, 33);
    s.muted = s.dark ? RGB(160, 160, 168) : RGB(105, 111, 122);
    s.line = s.dark ? RGB(60, 60, 66) : RGB(228, 230, 235);
    s.accent = s.dark ? RGB(88, 156, 255) : RGB(36, 112, 230);
    s.good = s.dark ? RGB(68, 214, 106) : RGB(30, 150, 70);
    s.hover = s.dark ? RGB(52, 52, 58) : RGB(240, 243, 248);
}

ComPtr<IDWriteTextFormat> fmt(ConnectState& s, float size, DWRITE_FONT_WEIGHT w) {
    ComPtr<IDWriteTextFormat> f;
    if (s.dw)
        s.dw->CreateTextFormat(L"Segoe UI", nullptr, w, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size,
                               L"ru-RU", &f);
    if (f) f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    return f;
}

void ensure(ConnectState& s) {
    if (!s.d2d) D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, s.d2d.GetAddressOf());
    if (!s.dw)
        DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                            reinterpret_cast<IUnknown**>(s.dw.GetAddressOf()));
    if (!s.fTitle) {
        s.fTitle = fmt(s, 20.0f, DWRITE_FONT_WEIGHT_BOLD);
        s.fText = fmt(s, 13.5f, DWRITE_FONT_WEIGHT_NORMAL);
        s.fSemi = fmt(s, 14.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
        s.fSmall = fmt(s, 12.0f, DWRITE_FONT_WEIGHT_NORMAL);
    }
    if (!s.rt && s.d2d) {
        RECT rc{};
        GetClientRect(s.hwnd, &rc);
        auto props = D2D1::RenderTargetProperties();
        s.d2d->CreateHwndRenderTarget(
            props, D2D1::HwndRenderTargetProperties(s.hwnd, D2D1::SizeU(UINT32(rc.right), UINT32(rc.bottom))), &s.rt);
        if (s.rt) s.rt->SetDpi(float(s.dpi), float(s.dpi));
    }
}

void text(ConnectState& s, const std::wstring& t, IDWriteTextFormat* f, D2D1_RECT_F r, COLORREF c,
          DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING, bool wrap = false) {
    if (!f || t.empty()) return;
    ComPtr<IDWriteTextLayout> lo;
    if (FAILED(s.dw->CreateTextLayout(t.c_str(), UINT32(t.size()), f, r.right - r.left, r.bottom - r.top, &lo))) return;
    lo->SetTextAlignment(align);
    lo->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    lo->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    if (!wrap) {
        DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        ComPtr<IDWriteInlineObject> ell;
        s.dw->CreateEllipsisTrimmingSign(f, &ell);
        lo->SetTrimming(&trim, ell.Get());
    }
    ComPtr<ID2D1SolidColorBrush> br;
    s.rt->CreateSolidColorBrush(col(c), &br);
    s.rt->DrawTextLayout(D2D1::Point2F(r.left, r.top), lo.Get(), br.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

void fillRound(ConnectState& s, D2D1_RECT_F r, float rad, COLORREF c) {
    ComPtr<ID2D1SolidColorBrush> br;
    s.rt->CreateSolidColorBrush(col(c), &br);
    s.rt->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), br.Get());
}

D2D1_RECT_F refreshRect() { return D2D1::RectF(kW - 28 - 90, 22, kW - 28, 44); }
D2D1_RECT_F connectRect() { return D2D1::RectF(306, 452, kW - 28, 484); }
float maxScroll(const ConnectState& s) {
    return std::max(0.0f, float(s.machines.size()) * kRowH - (kListBottom - kListTop));
}

void paint(ConnectState& s) {
    PAINTSTRUCT ps{};
    BeginPaint(s.hwnd, &ps);
    ensure(s);
    if (s.rt) {
        auto* rt = s.rt.Get();
        rt->BeginDraw();
        rt->Clear(col(s.bg));
        const float x = 28.0f, cw = kW - 56.0f;
        text(s, L"Подключиться к компьютеру", s.fTitle.Get(), D2D1::RectF(x, 16, x + cw - 96, 48), s.ink);
        text(s, L"Компьютеры из вашей сети Tailscale", s.fSmall.Get(), D2D1::RectF(x, 48, x + cw, 68), s.muted);
        text(s, s.loading ? L"Поиск…" : L"Обновить", s.fSmall.Get(), refreshRect(),
             s.hot == HotRefresh ? s.ink : s.accent, DWRITE_TEXT_ALIGNMENT_TRAILING);

        fillRound(s, D2D1::RectF(x - 8, kListTop - 6, x + cw + 8, kListBottom + 6), 12.0f, s.card);
        rt->PushAxisAlignedClip(D2D1::RectF(x - 8, kListTop - 4, x + cw + 8, kListBottom + 4),
                                D2D1_ANTIALIAS_MODE_ALIASED);
        if (s.machines.empty()) {
            std::wstring msg = s.loading ? L"Ищем компьютеры в сети Tailscale…"
                               : !s.error.empty() ? s.error
                                                  : L"Других компьютеров в сети сейчас нет. Включите их или введите адрес ниже.";
            text(s, msg, s.fText.Get(), D2D1::RectF(x + 8, kListTop + 20, x + cw - 8, kListTop + 100), s.muted,
                 DWRITE_TEXT_ALIGNMENT_CENTER, true);
        }
        ComPtr<ID2D1SolidColorBrush> lineBr, dotBr;
        rt->CreateSolidColorBrush(col(s.line), &lineBr);
        for (size_t i = 0; i < s.machines.size(); ++i) {
            const auto& m = s.machines[i];
            const float top = kListTop + float(i) * kRowH - s.scroll;
            if (top + kRowH < kListTop - 4 || top > kListBottom + 4) continue;
            if (s.hot == int(i)) fillRound(s, D2D1::RectF(x - 4, top + 2, x + cw + 4, top + kRowH - 2), 9.0f, s.hover);
            if (i > 0) rt->DrawLine(D2D1::Point2F(x + 4, top + 0.5f), D2D1::Point2F(x + cw - 4, top + 0.5f), lineBr.Get());
            COLORREF dot = m.probe == ProbeYes ? s.good : s.muted;
            rt->CreateSolidColorBrush(col(dot), &dotBr);
            rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + 10, top + kRowH * 0.5f), 4.5f, 4.5f), dotBr.Get());
            std::wstring title = m.name + (m.last ? L"  \u00B7 последний" : L"");
            text(s, title, s.fSemi.Get(), D2D1::RectF(x + 26, top + 7, x + cw - 110, top + 29), s.ink);
            std::wstring status = m.probe == ProbeYes  ? L"В сети \u00B7 Доступ установлен"
                                  : m.probe == ProbeNo ? L"В сети \u00B7 Доступ не отвечает"
                                                       : L"В сети \u00B7 проверка…";
            text(s, status, s.fSmall.Get(), D2D1::RectF(x + 26, top + 29, x + cw - 110, top + 47),
                 m.probe == ProbeYes ? s.good : s.muted);
            text(s, L"Подключиться", s.fSmall.Get(), D2D1::RectF(x + cw - 110, top, x + cw - 8, top + kRowH),
                 s.hot == int(i) ? s.accent : s.muted, DWRITE_TEXT_ALIGNMENT_TRAILING);
        }
        rt->PopAxisAlignedClip();

        rt->DrawLine(D2D1::Point2F(x, 418.5f), D2D1::Point2F(x + cw, 418.5f), lineBr.Get());
        text(s, L"Или введите имя компьютера, адрес или ссылку прямой сети с кодом:", s.fSmall.Get(),
             D2D1::RectF(x, 424, x + cw, 446), s.muted);
        const D2D1_RECT_F cr = connectRect();
        COLORREF btn = s.hot == HotConnect ? RGB(std::min(255, GetRValue(s.accent) + 18),
                                                 std::min(255, GetGValue(s.accent) + 18),
                                                 std::min(255, GetBValue(s.accent) + 10))
                                           : s.accent;
        fillRound(s, cr, 8.0f, btn);
        text(s, L"Подключиться", s.fSemi.Get(), cr, RGB(255, 255, 255), DWRITE_TEXT_ALIGNMENT_CENTER);
        text(s, L"Компьютер откроется в отдельном окне. F11 или двойной щелчок по заголовку — во весь экран.",
             s.fSmall.Get(), D2D1::RectF(x, 496, x + cw, 540), s.muted, DWRITE_TEXT_ALIGNMENT_LEADING, true);
        if (rt->EndDraw() == D2DERR_RECREATE_TARGET) s.rt.Reset();
    }
    EndPaint(s.hwnd, &ps);
}

int hitTest(const ConnectState& s, LPARAM lp) {
    const float k = 96.0f / float(s.dpi);
    const float x = float(GET_X_LPARAM(lp)) * k, y = float(GET_Y_LPARAM(lp)) * k;
    auto in = [&](D2D1_RECT_F r) { return x >= r.left && x < r.right && y >= r.top && y < r.bottom; };
    if (in(refreshRect())) return HotRefresh;
    if (in(connectRect())) return HotConnect;
    if (y >= kListTop && y < kListBottom && x >= 20 && x < kW - 20) {
        int idx = int((y - kListTop + s.scroll) / kRowH);
        if (idx >= 0 && idx < int(s.machines.size())) return idx;
    }
    return HotNone;
}

void layoutEdit(ConnectState& s) {
    if (!s.edit) return;
    auto px = [&](float v) { return MulDiv(int(v), int(s.dpi), 96); };
    MoveWindow(s.edit, px(28), px(454), px(270), px(28), TRUE);
    if (s.editFont) DeleteObject(s.editFont);
    s.editFont = CreateFontW(-px(15), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                             L"Segoe UI");
    SendMessageW(s.edit, WM_SETFONT, WPARAM(s.editFont), TRUE);
    SendMessageW(s.edit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(px(6), px(6)));
}

void startScan(ConnectState& s) {
    const unsigned gen = ++s.gen;
    s.loading = true;
    s.error.clear();
    InvalidateRect(s.hwnd, nullptr, FALSE);
    HWND hwnd = s.hwnd;
    const std::wstring last = tv::viewer::lastName();
    std::thread([hwnd, gen, last] {
        auto res = std::make_unique<ListResult>();
        res->gen = gen;
        std::string raw, err;
        if (!tv::tailscale(L"status --json", raw, err)) {
            res->error = L"Tailscale недоступен: " + tv::i18n::toWide(err) +
                         L". Запустите Tailscale и войдите в учётную запись.";
        } else {
            auto doc = tv::JsonDoc::parse(raw);
            auto peers = doc.root()["Peer"];
            peers.forEachObject([&](std::string_view, tv::JsonVal p) {
                if (!p.boolean("Online", false)) return;
                std::string dns = p.str("DNSName");
                if (!dns.empty() && dns.back() == '.') dns.pop_back();
                std::string host = p.str("HostName");
                if (dns.empty()) return;
                Machine m;
                m.dns = tv::i18n::toWide(dns);
                m.name = tv::i18n::toWide(host.empty() ? dns.substr(0, dns.find('.')) : host);
                m.last = !last.empty() && _wcsicmp(m.name.c_str(), last.c_str()) == 0;
                res->machines.push_back(std::move(m));
            });
            std::sort(res->machines.begin(), res->machines.end(), [](const Machine& a, const Machine& b) {
                if (a.last != b.last) return a.last;
                return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
            });
        }
        std::vector<std::wstring> dnsList;
        for (const auto& m : res->machines) dnsList.push_back(m.dns);
        if (PostMessageW(hwnd, kListMsg, 0, reinterpret_cast<LPARAM>(res.get()))) res.release();
        for (const auto& dns : dnsList) {
            std::thread([hwnd, gen, dns] {
                std::string body, err;
                bool ok = tv::http::getString(L"https://" + dns + L":7443/api/device", body, err, L"Dostup/1.1",
                                              L"Accept: application/json\r\n", 64 * 1024, 2500, 2500);
                if (ok) {
                    auto d = tv::JsonDoc::parse(body);
                    ok = d.root().isObject() && d.root().str("service") == "tailremote";
                }
                auto pr = std::make_unique<ProbeResult>();
                pr->gen = gen;
                pr->dns = dns;
                pr->ok = ok;
                if (PostMessageW(hwnd, kProbeMsg, 0, reinterpret_cast<LPARAM>(pr.get()))) pr.release();
            }).detach();
        }
    }).detach();
}

void connectTo(ConnectState& s, size_t idx) {
    if (idx >= s.machines.size()) return;
    const auto& m = s.machines[idx];
    if (tv::launchViewer(L"https://" + m.dns + L":7443", m.name)) DestroyWindow(s.hwnd);
}

void connectManual(ConnectState& s) {
    wchar_t buf[2048]{};
    GetWindowTextW(s.edit, buf, ARRAYSIZE(buf));
    const std::wstring url = tv::viewer::normalizeAddress(buf);
    if (url.empty()) {
        SetFocus(s.edit);
        return;
    }
    const std::wstring name = tv::viewer::hostOf(url);
    if (tv::launchViewer(url, name)) {
        tv::viewer::rememberLast(url, name, true);
        DestroyWindow(s.hwnd);
    }
}

LRESULT CALLBACK connectProc(HWND w, UINT msg, WPARAM a, LPARAM b) {
    ConnectState* s = gC;
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        if (s) {
            paint(*s);
            return 0;
        }
        break;
    case WM_SIZE:
        if (s && s->rt) s->rt->Resize(D2D1::SizeU(LOWORD(b), HIWORD(b)));
        return 0;
    case WM_CTLCOLOREDIT:
        if (s) {
            HDC dc = reinterpret_cast<HDC>(a);
            SetTextColor(dc, s->ink);
            SetBkColor(dc, s->card);
            if (!s->editBrush) s->editBrush = CreateSolidBrush(s->card);
            return reinterpret_cast<LRESULT>(s->editBrush);
        }
        break;
    case WM_MOUSEMOVE:
        if (s) {
            int hot = hitTest(*s, b);
            if (hot != s->hot) {
                s->hot = hot;
                InvalidateRect(w, nullptr, FALSE);
            }
            TRACKMOUSEEVENT tme{sizeof tme, TME_LEAVE, w, 0};
            TrackMouseEvent(&tme);
        }
        return 0;
    case WM_MOUSELEAVE:
        if (s && s->hot != HotNone) {
            s->hot = HotNone;
            InvalidateRect(w, nullptr, FALSE);
        }
        return 0;
    case WM_SETCURSOR:
        if (s && LOWORD(b) == HTCLIENT && s->hot != HotNone) {
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
            return TRUE;
        }
        break;
    case WM_MOUSEWHEEL:
        if (s) {
            s->scroll = std::clamp(s->scroll - float(GET_WHEEL_DELTA_WPARAM(a)) / 120.0f * kRowH, 0.0f, maxScroll(*s));
            InvalidateRect(w, nullptr, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (s) {
            int hit = hitTest(*s, b);
            if (hit == HotRefresh && !s->loading) startScan(*s);
            else if (hit == HotConnect) connectManual(*s);
            else if (hit >= 0) connectTo(*s, size_t(hit));
        }
        return 0;
    case kListMsg: {
        std::unique_ptr<ListResult> res(reinterpret_cast<ListResult*>(b));
        if (s && res->gen == s->gen) {
            s->machines = std::move(res->machines);
            s->error = std::move(res->error);
            s->loading = false;
            s->scroll = 0.0f;
            s->hot = HotNone;
            InvalidateRect(w, nullptr, FALSE);
        }
        return 0;
    }
    case kProbeMsg: {
        std::unique_ptr<ProbeResult> pr(reinterpret_cast<ProbeResult*>(b));
        if (s && pr->gen == s->gen) {
            for (auto& m : s->machines)
                if (m.dns == pr->dns) m.probe = pr->ok ? ProbeYes : ProbeNo;
            InvalidateRect(w, nullptr, FALSE);
        }
        return 0;
    }
    case WM_DPICHANGED:
        if (s) {
            s->dpi = HIWORD(a);
            if (s->rt) s->rt->SetDpi(float(s->dpi), float(s->dpi));
            const RECT* r = reinterpret_cast<const RECT*>(b);
            SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            layoutEdit(*s);
            InvalidateRect(w, nullptr, FALSE);
        }
        return 0;
    case WM_DESTROY:
        if (s) {
            if (s->editFont) DeleteObject(s->editFont);
            if (s->editBrush) DeleteObject(s->editBrush);
            s->editFont = nullptr;
            s->editBrush = nullptr;
            s->rt.Reset();
        }
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(w, msg, a, b);
}

RECT windowRect(UINT dpi) {
    RECT r{0, 0, MulDiv(int(kW), int(dpi), 96), MulDiv(int(kH), int(dpi), 96)};
    AdjustWindowRectExForDpi(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE, 0, dpi);
    return r;
}

} // namespace

namespace tv {

int runConnectWindow(HINSTANCE instance) {
    if (HWND existing = FindWindowW(kConnectClass, nullptr)) {
        if (IsIconic(existing)) ShowWindow(existing, SW_RESTORE);
        SetForegroundWindow(existing);
        return 0;
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    WNDCLASSW wc{};
    wc.lpfnWndProc = connectProc;
    wc.hInstance = instance;
    wc.lpszClassName = kConnectClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(101));
    RegisterClassW(&wc);

    ConnectState state;
    gC = &state;
    initColors(state);
    state.dpi = GetDpiForSystem();
    RECT wr = windowRect(state.dpi);
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const int ww = wr.right - wr.left, wh = wr.bottom - wr.top;
    state.hwnd = CreateWindowExW(0, kConnectClass, L"Подключиться к компьютеру — Доступ",
                                 WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                                 work.left + std::max(0, int((work.right - work.left - ww) / 2)),
                                 work.top + std::max(0, int((work.bottom - work.top - wh) / 2)), ww, wh, nullptr,
                                 nullptr, instance, nullptr);
    if (!state.hwnd) {
        gC = nullptr;
        CoUninitialize();
        return 1;
    }
    const UINT actual = GetDpiForWindow(state.hwnd);
    if (actual && actual != state.dpi) {
        state.dpi = actual;
        RECT r2 = windowRect(actual);
        SetWindowPos(state.hwnd, nullptr, 0, 0, r2.right - r2.left, r2.bottom - r2.top, SWP_NOMOVE | SWP_NOZORDER);
    }
    BOOL dark = state.dark ? TRUE : FALSE;
    DwmSetWindowAttribute(state.hwnd, 20, &dark, sizeof dark);
    state.edit = CreateWindowExW(0, L"EDIT", tv::viewer::lastManual().c_str(),
                                 WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL, 0, 0,
                                 10, 10, state.hwnd, reinterpret_cast<HMENU>(INT_PTR(kEditId)), instance, nullptr);
    SendMessageW(state.edit, EM_SETCUEBANNER, TRUE, LPARAM(L"например, office-pc или http://192.168.1.5:7444/t/…"));
    layoutEdit(state);
    ShowWindow(state.hwnd, SW_SHOWNORMAL);
    SetForegroundWindow(state.hwnd);
    startScan(state);

    MSG m{};
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE) {
            DestroyWindow(state.hwnd);
            continue;
        }
        if (m.message == WM_KEYDOWN && m.wParam == VK_RETURN && m.hwnd == state.edit) {
            connectManual(state);
            continue;
        }
        if (m.message == WM_KEYDOWN && m.wParam == VK_F5) {
            if (!state.loading) startScan(state);
            continue;
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    gC = nullptr;
    CoUninitialize();
    return 0;
}

} // namespace tv
