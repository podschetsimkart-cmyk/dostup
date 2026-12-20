#include "Viewer.h"
#include <shellapi.h>
#include <shlobj.h>
#include <commctrl.h>
#include <wrl.h>
#include <WebView2.h>
#include <algorithm>
#include <cwctype>
#include <string>

namespace {
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

constexpr wchar_t kViewerClass[] = L"Dostup.Viewer";
constexpr wchar_t kRegKey[] = L"Software\\Dostup\\Viewer";
constexpr UINT kForwardKeyMsg = WM_APP + 41;
constexpr wchar_t kWebView2Page[] = L"https://developer.microsoft.com/microsoft-edge/webview2/";

struct ViewerState {
    HWND hwnd = nullptr;
    ComPtr<ICoreWebView2Environment> env;
    ComPtr<ICoreWebView2Controller> controller;
    ComPtr<ICoreWebView2> web;
    std::wstring url, name;
    bool fullscreen = false;
    WINDOWPLACEMENT placement{sizeof(WINDOWPLACEMENT)};
    LONG_PTR savedStyle = 0;
    HHOOK hook = nullptr;
};
ViewerState* gViewer = nullptr;

std::wstring exePath() {
    std::wstring path(MAX_PATH, L'\0');
    for (;;) {
        DWORD n = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
        if (n == 0) return {};
        if (n < path.size()) {
            path.resize(n);
            return path;
        }
        path.resize(path.size() * 2);
    }
}

std::wstring titleFor(const std::wstring& name) {
    return L"\u0414\u043E\u0441\u0442\u0443\u043F \u2014 " + name;
}

std::wstring stripQuotes(std::wstring s) {
    s.erase(std::remove(s.begin(), s.end(), L'"'), s.end());
    return s;
}

std::wstring trim(const std::wstring& s) {
    size_t a = 0, b = s.size();
    while (a < b && iswspace(s[a])) ++a;
    while (b > a && iswspace(s[b - 1])) --b;
    return s.substr(a, b - a);
}

void regWrite(const wchar_t* name, const std::wstring& value) {
    RegSetKeyValueW(HKEY_CURRENT_USER, kRegKey, name, REG_SZ, value.c_str(),
                    DWORD((value.size() + 1) * sizeof(wchar_t)));
}

std::wstring regRead(const wchar_t* name) {
    wchar_t buf[2048]{};
    DWORD sz = sizeof(buf);
    if (RegGetValueW(HKEY_CURRENT_USER, kRegKey, name, RRF_RT_REG_SZ, nullptr, buf, &sz) != ERROR_SUCCESS) return {};
    return buf;
}

void showMissingRuntime() {
    TASKDIALOG_BUTTON buttons[] = {
        {1001, L"Скачать WebView2"},
        {IDCANCEL, L"Закрыть"},
    };
    TASKDIALOGCONFIG cfg{sizeof(cfg)};
    cfg.hInstance = GetModuleHandleW(nullptr);
    cfg.pszWindowTitle = L"\u0414\u043E\u0441\u0442\u0443\u043F";
    cfg.pszMainIcon = TD_WARNING_ICON;
    cfg.pszMainInstruction = L"Не найден компонент Microsoft Edge WebView2";
    cfg.pszContent =
        L"Для встроенного просмотра удалённого рабочего стола нужен WebView2 Runtime от Microsoft. "
        L"Обычно он уже есть в Windows 10 и 11. Установите его с официальной страницы Microsoft и попробуйте снова.";
    cfg.pButtons = buttons;
    cfg.cButtons = ARRAYSIZE(buttons);
    cfg.nDefaultButton = 1001;
    int pressed = 0;
    if (SUCCEEDED(TaskDialogIndirect(&cfg, &pressed, nullptr, nullptr)) && pressed == 1001)
        ShellExecuteW(nullptr, L"open", kWebView2Page, nullptr, nullptr, SW_SHOWNORMAL);
}

void showError(HWND owner, const std::wstring& text) {
    MessageBoxW(owner, text.c_str(), L"\u0414\u043E\u0441\u0442\u0443\u043F", MB_ICONWARNING);
}

std::wstring userDataFolder() {
    PWSTR base = nullptr;
    std::wstring out;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &base)) && base) {
        out = std::wstring(base) + L"\\Dostup\\WebView2";
        CoTaskMemFree(base);
    }
    if (!out.empty()) SHCreateDirectoryExW(nullptr, out.c_str(), nullptr);
    return out;
}

void resizeWebView() {
    if (!gViewer || !gViewer->controller) return;
    RECT rc{};
    GetClientRect(gViewer->hwnd, &rc);
    gViewer->controller->put_Bounds(rc);
}

void setFullscreen(bool on) {
    auto* v = gViewer;
    if (!v || v->fullscreen == on) return;
    HWND w = v->hwnd;
    if (on) {
        v->placement.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(w, &v->placement);
        v->savedStyle = GetWindowLongPtrW(w, GWL_STYLE);
        MONITORINFO mi{sizeof mi};
        GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), &mi);
        SetWindowLongPtrW(w, GWL_STYLE, (v->savedStyle & ~WS_OVERLAPPEDWINDOW) | WS_POPUP | WS_VISIBLE);
        SetWindowPos(w, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
    } else {
        SetWindowLongPtrW(w, GWL_STYLE, v->savedStyle ? v->savedStyle : (WS_OVERLAPPEDWINDOW | WS_VISIBLE));
        SetWindowPlacement(w, &v->placement);
        SetWindowPos(w, nullptr, 0, 0, 0, 0,
                     SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER);
    }
    v->fullscreen = on;
    resizeWebView();
}

// Keys Windows keeps for itself (Win, Alt+Tab in full screen) are captured with a low-level hook
// while the viewer is in front and re-dispatched into the page so the web viewer sends them to the remote.
LRESULT CALLBACK keyboardHook(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION && gViewer && gViewer->web && GetForegroundWindow() == gViewer->hwnd) {
        const auto* k = reinterpret_cast<const KBDLLHOOKSTRUCT*>(l);
        if (!(k->flags & LLKHF_INJECTED)) {
            const bool down = (w == WM_KEYDOWN || w == WM_SYSKEYDOWN);
            const bool isWin = k->vkCode == VK_LWIN || k->vkCode == VK_RWIN;
            const bool isAltTab = gViewer->fullscreen && k->vkCode == VK_TAB && (k->flags & LLKHF_ALTDOWN);
            if (isWin || isAltTab) {
                PostMessageW(gViewer->hwnd, kForwardKeyMsg, k->vkCode, down ? 1 : 0);
                return 1;
            }
        }
    }
    return CallNextHookEx(nullptr, code, w, l);
}

void forwardKey(DWORD vk, bool down) {
    if (!gViewer || !gViewer->web) return;
    const wchar_t* codeName = vk == VK_LWIN ? L"MetaLeft" : vk == VK_RWIN ? L"MetaRight" : L"Tab";
    const wchar_t* keyName = (vk == VK_LWIN || vk == VK_RWIN) ? L"Meta" : L"Tab";
    const bool alt = vk == VK_TAB;
    const bool meta = vk != VK_TAB && down;
    std::wstring script = L"(function(){var t=document.activeElement||document.body;t.dispatchEvent(new KeyboardEvent('";
    script += down ? L"keydown" : L"keyup";
    script += L"',{code:'";
    script += codeName;
    script += L"',key:'";
    script += keyName;
    script += L"',bubbles:true,cancelable:true,altKey:";
    script += alt ? L"true" : L"false";
    script += L",metaKey:";
    script += meta ? L"true" : L"false";
    script += L"}));})();";
    gViewer->web->ExecuteScript(script.c_str(),
                                Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
                                    [](HRESULT, LPCWSTR) -> HRESULT { return S_OK; })
                                    .Get());
}

void setupWebView(ICoreWebView2Controller* controller) {
    auto* v = gViewer;
    if (!v || !controller) return;
    v->controller = controller;
    controller->get_CoreWebView2(&v->web);
    if (!v->web) return;

    ComPtr<ICoreWebView2Settings> settings;
    if (SUCCEEDED(v->web->get_Settings(&settings)) && settings) {
        settings->put_AreDevToolsEnabled(FALSE);
        settings->put_IsStatusBarEnabled(FALSE);
        settings->put_AreDefaultContextMenusEnabled(FALSE);
        settings->put_IsZoomControlEnabled(FALSE);
        ComPtr<ICoreWebView2Settings3> s3;
        if (SUCCEEDED(settings.As(&s3)) && s3) s3->put_AreBrowserAcceleratorKeysEnabled(FALSE);
    }

    EventRegistrationToken token{};
    controller->add_AcceleratorKeyPressed(
        Callback<ICoreWebView2AcceleratorKeyPressedEventHandler>(
            [](ICoreWebView2Controller*, ICoreWebView2AcceleratorKeyPressedEventArgs* args) -> HRESULT {
                COREWEBVIEW2_KEY_EVENT_KIND kind{};
                UINT vk = 0;
                args->get_KeyEventKind(&kind);
                args->get_VirtualKey(&vk);
                if (vk == VK_F11) {
                    if (kind == COREWEBVIEW2_KEY_EVENT_KIND_KEY_DOWN && gViewer) setFullscreen(!gViewer->fullscreen);
                    args->put_Handled(TRUE);
                }
                return S_OK;
            })
            .Get(),
        &token);

    v->web->add_ContainsFullScreenElementChanged(
        Callback<ICoreWebView2ContainsFullScreenElementChangedEventHandler>(
            [](ICoreWebView2* sender, IUnknown*) -> HRESULT {
                BOOL contains = FALSE;
                sender->get_ContainsFullScreenElement(&contains);
                setFullscreen(contains != FALSE);
                return S_OK;
            })
            .Get(),
        &token);

    v->web->add_NewWindowRequested(
        Callback<ICoreWebView2NewWindowRequestedEventHandler>(
            [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT {
                LPWSTR uri = nullptr;
                if (SUCCEEDED(args->get_Uri(&uri)) && uri) {
                    std::wstring target(uri);
                    CoTaskMemFree(uri);
                    args->put_Handled(TRUE);
                    if (target.rfind(L"http://", 0) == 0 || target.rfind(L"https://", 0) == 0)
                        tv::launchViewer(target, gViewer ? gViewer->name : tv::viewer::hostOf(target));
                }
                return S_OK;
            })
            .Get(),
        &token);

    v->web->add_PermissionRequested(
        Callback<ICoreWebView2PermissionRequestedEventHandler>(
            [](ICoreWebView2*, ICoreWebView2PermissionRequestedEventArgs* args) -> HRESULT {
                COREWEBVIEW2_PERMISSION_KIND kind{};
                args->get_PermissionKind(&kind);
                if (kind == COREWEBVIEW2_PERMISSION_KIND_CLIPBOARD_READ)
                    args->put_State(COREWEBVIEW2_PERMISSION_STATE_ALLOW);
                return S_OK;
            })
            .Get(),
        &token);

    // Keep our own window title («Доступ — <имя>») instead of the page title.
    controller->put_IsVisible(TRUE);
    resizeWebView();
    v->web->Navigate(v->url.c_str());
    controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
}

LRESULT CALLBACK viewerProc(HWND w, UINT msg, WPARAM a, LPARAM b) {
    switch (msg) {
    case WM_SIZE:
        resizeWebView();
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(a) != WA_INACTIVE && gViewer && gViewer->controller)
            gViewer->controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
        break;
    case WM_NCLBUTTONDBLCLK:
        if (a == HTCAPTION && gViewer) {
            setFullscreen(!gViewer->fullscreen);
            return 0;
        }
        break;
    case WM_KEYDOWN:
        if (a == VK_F11 && gViewer) {
            setFullscreen(!gViewer->fullscreen);
            return 0;
        }
        break;
    case kForwardKeyMsg:
        forwardKey(DWORD(a), b != 0);
        return 0;
    case WM_DPICHANGED: {
        const RECT* r = reinterpret_cast<const RECT*>(b);
        if (!gViewer || !gViewer->fullscreen)
            SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_ERASEBKGND: {
        RECT rc{};
        GetClientRect(w, &rc);
        FillRect(reinterpret_cast<HDC>(a), &rc, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        return 1;
    }
    case WM_DESTROY:
        if (gViewer) {
            if (gViewer->hook) UnhookWindowsHookEx(gViewer->hook);
            gViewer->hook = nullptr;
            if (gViewer->controller) gViewer->controller->Close();
            gViewer->web.Reset();
            gViewer->controller.Reset();
            gViewer->env.Reset();
        }
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(w, msg, a, b);
}

struct FindCtx {
    std::wstring cls, title;
    HWND found = nullptr;
};

HWND findWindowExact(const wchar_t* cls, const std::wstring& title) {
    FindCtx ctx{cls, title, nullptr};
    EnumWindows(
        [](HWND h, LPARAM p) -> BOOL {
            auto* c = reinterpret_cast<FindCtx*>(p);
            wchar_t buf[256]{};
            GetClassNameW(h, buf, ARRAYSIZE(buf));
            if (c->cls != buf) return TRUE;
            if (!c->title.empty()) {
                wchar_t t[512]{};
                GetWindowTextW(h, t, ARRAYSIZE(t));
                if (c->title != t) return TRUE;
            }
            c->found = h;
            return FALSE;
        },
        reinterpret_cast<LPARAM>(&ctx));
    return ctx.found;
}

void bringToFront(HWND h) {
    if (IsIconic(h)) ShowWindow(h, SW_RESTORE);
    SetForegroundWindow(h);
}

} // namespace

namespace tv {
namespace viewer {

std::wstring hostOf(const std::wstring& url) {
    std::wstring s = url;
    auto scheme = s.find(L"://");
    if (scheme != std::wstring::npos) s = s.substr(scheme + 3);
    auto end = s.find_first_of(L"/?#");
    if (end != std::wstring::npos) s = s.substr(0, end);
    if (!s.empty() && s.front() != L'[') {
        auto colon = s.find(L':');
        if (colon != std::wstring::npos) s = s.substr(0, colon);
    }
    return s;
}

std::wstring normalizeAddress(const std::wstring& input) {
    std::wstring s = trim(stripQuotes(input));
    if (s.empty()) return {};
    std::wstring lower = s;
    for (auto& ch : lower) ch = wchar_t(towlower(ch));
    if (lower.rfind(L"http://", 0) == 0 || lower.rfind(L"https://", 0) == 0) return s;
    const bool hasPath = s.find(L'/') != std::wstring::npos;
    const bool hasPort = s.find(L':') != std::wstring::npos;
    if (hasPath || hasPort) return L"http://" + s;
    return L"https://" + s + L":7443";
}

void rememberLast(const std::wstring& url, const std::wstring& name, bool manual) {
    regWrite(L"LastUrl", url);
    regWrite(L"LastName", name);
    if (manual) regWrite(L"LastManual", url);
}

std::wstring lastName() { return regRead(L"LastName"); }
std::wstring lastManual() { return regRead(L"LastManual"); }

} // namespace viewer

bool launchViewer(const std::wstring& rawUrl, const std::wstring& rawName) {
    const std::wstring url = stripQuotes(rawUrl);
    std::wstring name = stripQuotes(rawName);
    if (url.empty()) return false;
    if (name.empty()) name = viewer::hostOf(url);
    viewer::rememberLast(url, name, false);
    if (HWND existing = findWindowExact(kViewerClass, titleFor(name))) {
        bringToFront(existing);
        return true;
    }
    const std::wstring exe = exePath();
    const std::wstring params = L"--viewer \"" + url + L"\" \"" + name + L"\"";
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", exe.c_str(), params.c_str(), nullptr,
                                                   SW_SHOWNORMAL)) > 32;
}

void launchConnectWindow() {
    if (HWND existing = findWindowExact(L"Dostup.Connect", L"")) {
        bringToFront(existing);
        return;
    }
    const std::wstring exe = exePath();
    ShellExecuteW(nullptr, L"open", exe.c_str(), L"--connect", nullptr, SW_SHOWNORMAL);
}

int runViewer(HINSTANCE instance, const std::wstring& rawUrl, const std::wstring& rawName) {
    const std::wstring url = stripQuotes(rawUrl);
    std::wstring name = stripQuotes(rawName);
    if (url.empty()) return 1;
    if (name.empty()) name = viewer::hostOf(url);

    LPWSTR version = nullptr;
    HRESULT hr = GetAvailableCoreWebView2BrowserVersionString(nullptr, &version);
    const bool hasRuntime = SUCCEEDED(hr) && version && *version;
    if (version) CoTaskMemFree(version);
    if (!hasRuntime) {
        showMissingRuntime();
        return 2;
    }

    if (HWND existing = findWindowExact(kViewerClass, titleFor(name))) {
        bringToFront(existing);
        return 0;
    }

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    WNDCLASSW wc{};
    wc.lpfnWndProc = viewerProc;
    wc.hInstance = instance;
    wc.lpszClassName = kViewerClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(101));
    RegisterClassW(&wc);

    ViewerState state;
    state.url = url;
    state.name = name;
    gViewer = &state;

    const UINT dpi = GetDpiForSystem();
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int w = std::min<int>(MulDiv(1280, dpi, 96), work.right - work.left);
    int h = std::min<int>(MulDiv(800, dpi, 96), work.bottom - work.top);
    int x = work.left + (work.right - work.left - w) / 2;
    int y = work.top + (work.bottom - work.top - h) / 2;
    state.hwnd = CreateWindowExW(0, kViewerClass, titleFor(name).c_str(), WS_OVERLAPPEDWINDOW, x, y, w, h, nullptr,
                                 nullptr, instance, nullptr);
    if (!state.hwnd) {
        gViewer = nullptr;
        CoUninitialize();
        return 1;
    }
    ShowWindow(state.hwnd, SW_SHOWNORMAL);
    UpdateWindow(state.hwnd);
    state.hook = SetWindowsHookExW(WH_KEYBOARD_LL, keyboardHook, instance, 0);

    const std::wstring udf = userDataFolder();
    hr = CreateCoreWebView2EnvironmentWithOptions(
        nullptr, udf.empty() ? nullptr : udf.c_str(), nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
                if (!gViewer) return S_OK;
                if (FAILED(result) || !env) {
                    showError(gViewer->hwnd, L"Не удалось запустить встроенный просмотр (WebView2).");
                    DestroyWindow(gViewer->hwnd);
                    return S_OK;
                }
                gViewer->env = env;
                return env->CreateCoreWebView2Controller(
                    gViewer->hwnd,
                    Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                        [](HRESULT res, ICoreWebView2Controller* controller) -> HRESULT {
                            if (!gViewer) return S_OK;
                            if (FAILED(res) || !controller) {
                                showError(gViewer->hwnd, L"Не удалось открыть окно просмотра (WebView2).");
                                DestroyWindow(gViewer->hwnd);
                                return S_OK;
                            }
                            setupWebView(controller);
                            return S_OK;
                        })
                        .Get());
            })
            .Get());
    if (FAILED(hr)) {
        showMissingRuntime();
        DestroyWindow(state.hwnd);
    }

    MSG m{};
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    gViewer = nullptr;
    CoUninitialize();
    return 0;
}

} // namespace tv
