#pragma once
#include <windows.h>

namespace tv {
// Opens (or brings to front) the «О программе» window: version, @stich_lab channel invite with QR,
// and the AGPL source/attribution line. Runs on the caller's message loop.
void showAboutWindow(HWND owner);
}
