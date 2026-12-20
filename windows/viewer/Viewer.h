#pragma once
#include <windows.h>
#include <string>

namespace tv {

// `Dostup.exe --viewer <url> [name]`: native window hosting the web viewer through WebView2.
int runViewer(HINSTANCE instance, const std::wstring& url, const std::wstring& name);

// `Dostup.exe --connect`: «Подключиться к компьютеру» window (Tailscale machines + manual address).
int runConnectWindow(HINSTANCE instance);

// Opens (or focuses) a viewer window for url in a separate process and remembers it as the last computer.
bool launchViewer(const std::wstring& url, const std::wstring& name);

// Opens (or focuses) the «Подключиться к компьютеру» window in a separate process.
void launchConnectWindow();

namespace viewer {
// Normalizes a typed address: full links are kept, "host:port"/"host/path" become http://,
// bare Tailscale names become https://<host>:7443.
std::wstring normalizeAddress(const std::wstring& input);
// Host part of a URL (for window titles).
std::wstring hostOf(const std::wstring& url);
void rememberLast(const std::wstring& url, const std::wstring& name, bool manual);
std::wstring lastName();
std::wstring lastManual();
} // namespace viewer

} // namespace tv
