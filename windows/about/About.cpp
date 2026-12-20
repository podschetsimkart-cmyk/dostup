#include "About.h"
#include "StichLab.h"
#include "I18n.h"
#include "updater/Updater.h"
#include <windowsx.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <string>

namespace {
using Microsoft::WRL::ComPtr;

constexpr wchar_t kAboutClass[] = L"Dostup.AboutWindow";
constexpr float kClientW = 400.0f;
constexpr float kClientH = 530.0f;

enum Hot { HotNone = 0, HotLink = 1, HotButton = 2, HotSource = 3 };

struct AboutState {
    ComPtr<ID2D1Factory> d2d;
    ComPtr<ID2D1HwndRenderTarget> rt;
    ComPtr<IDWriteFactory> dw;
    ComPtr<IDWriteTextFormat> fTitle, fText, fSmall, fLink, fButton;
    UINT dpi = 96;
    bool dark = false;
    int hot = HotNone;
    D2D1_RECT_F linkRect{}, buttonRect{}, sourceRect{};
    COLORREF bg{}, ink{}, muted{}, line{}, accent{};
};

AboutState* gAbout = nullptr;
HWND gAboutWnd = nullptr;

D2D1_COLOR_F color(COLORREF c, float a = 1.0f) {
    return D2D1::ColorF(GetRValue(c) / 255.0f, GetGValue(c) / 255.0f, GetBValue(c) / 255.0f, a);
}

void initColors(AboutState& s) {
    DWORD light = 1, sz = sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &sz);
    s.dark = !light;
    s.bg = s.dark ? RGB(32, 32, 35) : RGB(250, 250, 252);
    s.ink = s.dark ? RGB(242, 242, 245) : RGB(24, 27, 33);
    s.muted = s.dark ? RGB(160, 160, 168) : RGB(105, 111, 122);
    s.line = s.dark ? RGB(60, 60, 66) : RGB(228, 230, 235);
    s.accent = s.dark ? RGB(88, 156, 255) : RGB(36, 112, 230);
}

ComPtr<IDWriteTextFormat> makeFormat(AboutState& s, float size, DWRITE_FONT_WEIGHT weight) {
    ComPtr<IDWriteTextFormat> f;
    if (s.dw)
        s.dw->CreateTextFormat(L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                               size, L"ru-RU", &f);
    return f;
}

void ensureResources(HWND w, AboutState& s) {
    if (!s.d2d) D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, s.d2d.GetAddressOf());
    if (!s.dw)
        DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                            reinterpret_cast<IUnknown**>(s.dw.GetAddressOf()));
    if (!s.fTitle) {
        s.fTitle = makeFormat(s, 22.0f, DWRITE_FONT_WEIGHT_BOLD);
        s.fText = makeFormat(s, 14.0f, DWRITE_FONT_WEIGHT_NORMAL);
        s.fSmall = makeFormat(s, 12.0f, DWRITE_FONT_WEIGHT_NORMAL);
        s.fLink = makeFormat(s, 14.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
        s.fButton = makeFormat(s, 14.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    }
    if (!s.rt && s.d2d) {
        RECT rc{};
        GetClientRect(w, &rc);
        auto props = D2D1::RenderTargetProperties();
        props.dpiX = props.dpiY = float(s.dpi);
        s.d2d->CreateHwndRenderTarget(
            props, D2D1::HwndRenderTargetProperties(w, D2D1::SizeU(UINT32(rc.right), UINT32(rc.bottom))), &s.rt);
        if (s.rt) s.rt->SetDpi(float(s.dpi), float(s.dpi));
    }
}

void drawText(AboutState& s, const std::wstring& text, IDWriteTextFormat* fmt, D2D1_RECT_F r, COLORREF c,
              DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING, bool underline = false) {
    if (!fmt || text.empty()) return;
    ComPtr<IDWriteTextLayout> lo;
    if (FAILED(s.dw->CreateTextLayout(text.c_str(), UINT32(text.size()), fmt, r.right - r.left, r.bottom - r.top, &lo)))
        return;
    lo->SetTextAlignment(align);
    lo->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    lo->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
    if (underline) lo->SetUnderline(TRUE, DWRITE_TEXT_RANGE{0, UINT32(text.size())});
    ComPtr<ID2D1SolidColorBrush> br;
    s.rt->CreateSolidColorBrush(color(c), &br);
    s.rt->DrawTextLayout(D2D1::Point2F(r.left, r.top), lo.Get(), br.Get());
}

void paint(HWND w, AboutState& s) {
    PAINTSTRUCT ps{};
    BeginPaint(w, &ps);
    ensureResources(w, s);
    if (s.rt) {
        auto& rt = s.rt;
        rt->BeginDraw();
        rt->Clear(color(s.bg));
        ComPtr<ID2D1SolidColorBrush> lineBr;
        rt->CreateSolidColorBrush(color(s.line), &lineBr);

        const float x = 28.0f, cw = kClientW - 56.0f;
        drawText(s, L"\u0414\u043E\u0441\u0442\u0443\u043F", s.fTitle.Get(), D2D1::RectF(x, 20, x + cw, 52), s.ink);
        std::wstring ver = L"\u0412\u0435\u0440\u0441\u0438\u044F " + tv::i18n::toWide(tv::updater::currentVersion());
        drawText(s, ver, s.fSmall.Get(), D2D1::RectF(x, 52, x + cw, 70), s.muted);
        drawText(s, L"Удалённый рабочий стол Windows через Tailscale.", s.fText.Get(),
                 D2D1::RectF(x, 74, x + cw, 96), s.ink);
        rt->DrawLine(D2D1::Point2F(x, 110.5f), D2D1::Point2F(x + cw, 110.5f), lineBr.Get(), 1.0f);

        drawText(s, L"Подпишитесь на Telegram-канал @stich_lab — новости, обновления и полезные программы.",
                 s.fText.Get(), D2D1::RectF(x, 120, x + cw, 166), s.ink, DWRITE_TEXT_ALIGNMENT_CENTER);

        const float qrSize = 184.0f;
        stichlab::drawQr(rt.Get(), (kClientW - qrSize) * 0.5f, 172.0f, qrSize, float(s.dpi) / 96.0f);

        s.linkRect = D2D1::RectF(x, 362, x + cw, 386);
        drawText(s, L"t.me/stich_lab", s.fLink.Get(), s.linkRect, s.accent, DWRITE_TEXT_ALIGNMENT_CENTER,
                 s.hot == HotLink);

        const float bw = 250.0f, bh = 38.0f, bx = (kClientW - bw) * 0.5f, by = 394.0f;
        s.buttonRect = D2D1::RectF(bx, by, bx + bw, by + bh);
        ComPtr<ID2D1SolidColorBrush> btnBr;
        COLORREF btn = s.hot == HotButton ? RGB(std::min(255, GetRValue(s.accent) + 18),
                                                std::min(255, GetGValue(s.accent) + 18),
                                                std::min(255, GetBValue(s.accent) + 10))
                                          : s.accent;
        rt->CreateSolidColorBrush(color(btn), &btnBr);
        rt->FillRoundedRectangle(D2D1::RoundedRect(s.buttonRect, 9.0f, 9.0f), btnBr.Get());
        drawText(s, L"Открыть канал @stich_lab", s.fButton.Get(), s.buttonRect, RGB(255, 255, 255),
                 DWRITE_TEXT_ALIGNMENT_CENTER);

        rt->DrawLine(D2D1::Point2F(x, 452.5f), D2D1::Point2F(x + cw, 452.5f), lineBr.Get(), 1.0f);
        s.sourceRect = D2D1::RectF(x, 460, x + cw, 512);
        drawText(s, L"Основано на TailRemote (AGPL-3.0). Исходный код: https://github.com/podschetsimkart-cmyk/dostup",
                 s.fSmall.Get(), s.sourceRect, s.hot == HotSource ? s.accent : s.muted, DWRITE_TEXT_ALIGNMENT_CENTER,
                 s.hot == HotSource);

        if (rt->EndDraw() == D2DERR_RECREATE_TARGET) s.rt.Reset();
    }
    EndPaint(w, &ps);
}

bool inRect(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}

int hitTest(const AboutState& s, LPARAM lp) {
    const float scale = 96.0f / float(s.dpi);
    const float x = float(GET_X_LPARAM(lp)) * scale, y = float(GET_Y_LPARAM(lp)) * scale;
    if (inRect(s.buttonRect, x, y)) return HotButton;
    if (inRect(s.linkRect, x, y)) return HotLink;
    if (inRect(s.sourceRect, x, y)) return HotSource;
    return HotNone;
}

void openUrl(HWND w, const wchar_t* url) {
    ShellExecuteW(w, L"open", url, nullptr, nullptr, SW_SHOWNORMAL);
}

RECT windowRectForClient(UINT dpi) {
    RECT r{0, 0, MulDiv(int(kClientW), int(dpi), 96), MulDiv(int(kClientH), int(dpi), 96)};
    AdjustWindowRectExForDpi(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE, 0, dpi);
    return r;
}

LRESULT CALLBACK aboutProc(HWND w, UINT msg, WPARAM a, LPARAM b) {
    AboutState* s = gAbout;
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        if (s) {
            paint(w, *s);
            return 0;
        }
        break;
    case WM_SIZE:
        if (s && s->rt) s->rt->Resize(D2D1::SizeU(LOWORD(b), HIWORD(b)));
        return 0;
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
    case WM_LBUTTONUP:
        if (s) {
            int hit = hitTest(*s, b);
            if (hit == HotLink || hit == HotButton) openUrl(w, stichlab::kChannelUrl);
            else if (hit == HotSource) openUrl(w, stichlab::kSourceUrl);
        }
        return 0;
    case WM_KEYDOWN:
        if (a == VK_ESCAPE) {
            DestroyWindow(w);
            return 0;
        }
        if (a == VK_RETURN) {
            openUrl(w, stichlab::kChannelUrl);
            return 0;
        }
        break;
    case WM_DPICHANGED:
        if (s) {
            s->dpi = HIWORD(a);
            if (s->rt) s->rt->SetDpi(float(s->dpi), float(s->dpi));
            const RECT* r = reinterpret_cast<const RECT*>(b);
            SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            InvalidateRect(w, nullptr, FALSE);
        }
        return 0;
    case WM_DESTROY:
        delete gAbout;
        gAbout = nullptr;
        gAboutWnd = nullptr;
        return 0;
    }
    return DefWindowProcW(w, msg, a, b);
}

} // namespace

namespace tv {

void showAboutWindow(HWND owner) {
    if (gAboutWnd && IsWindow(gAboutWnd)) {
        ShowWindow(gAboutWnd, SW_SHOWNORMAL);
        SetForegroundWindow(gAboutWnd);
        return;
    }
    HINSTANCE inst = GetModuleHandleW(nullptr);
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = aboutProc;
        wc.hInstance = inst;
        wc.lpszClassName = kAboutClass;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(101));
        registered = RegisterClassW(&wc) != 0;
    }
    gAbout = new AboutState();
    initColors(*gAbout);

    POINT anchor{};
    GetCursorPos(&anchor);
    HMONITOR mon = owner ? MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST)
                         : MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof mi};
    GetMonitorInfoW(mon, &mi);
    UINT monDpiX = 96, monDpiY = 96;
    using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
    if (HMODULE shcore = LoadLibraryW(L"shcore.dll")) {
        if (auto fn = reinterpret_cast<GetDpiForMonitorFn>(GetProcAddress(shcore, "GetDpiForMonitor")))
            fn(mon, 0, &monDpiX, &monDpiY);
        FreeLibrary(shcore);
    }
    gAbout->dpi = monDpiX ? monDpiX : 96;
    RECT wr = windowRectForClient(gAbout->dpi);
    const int ww = wr.right - wr.left, wh = wr.bottom - wr.top;
    const RECT& work = mi.rcWork;
    const int x = work.left + std::max(0, int((work.right - work.left - ww) / 2));
    const int y = work.top + std::max(0, int((work.bottom - work.top - wh) / 2));

    gAboutWnd = CreateWindowExW(0, kAboutClass, L"О программе — Доступ", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                                x, y, ww, wh, owner, nullptr, inst, nullptr);
    if (!gAboutWnd) {
        delete gAbout;
        gAbout = nullptr;
        return;
    }
    const UINT actual = GetDpiForWindow(gAboutWnd);
    if (actual && actual != gAbout->dpi) {
        gAbout->dpi = actual;
        RECT r2 = windowRectForClient(actual);
        SetWindowPos(gAboutWnd, nullptr, 0, 0, r2.right - r2.left, r2.bottom - r2.top, SWP_NOMOVE | SWP_NOZORDER);
    }
    BOOL dark = gAbout->dark ? TRUE : FALSE;
    DwmSetWindowAttribute(gAboutWnd, 20, &dark, sizeof dark);
    ShowWindow(gAboutWnd, SW_SHOWNORMAL);
    SetForegroundWindow(gAboutWnd);
}

} // namespace tv
