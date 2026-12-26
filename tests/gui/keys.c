// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// The Mac's keyboard in a Windows program, see tests/gui/run.sh, whose script presses keys by Apple's own codes and with the characters
// that the Mac gives them: the virtual key, the scan code with E0 before it as WM_KEYDOWN has them, and the character that WM_CHAR brings.
#include <windows.h>
#include <stdio.h>

static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) {
        if (a != VK_SHIFT) printf("%s%02X:%s%02X", a == 'Z' ? "" : "|", (unsigned)a, b >> 24 & 1 ? "E0" : "", (unsigned)(b >> 16 & 0xFF));
        if (a == 'Z') PostQuitMessage(0);
    }
    if (m == WM_CHAR) printf("=%u", (unsigned)a);
    // F10 alone would go to the menu.
    return m == WM_SYSKEYDOWN || m == WM_SYSKEYUP ? 0 : DefWindowProcA(w, m, a, b);
}
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    WNDCLASSA c = { .lpfnWndProc = proc, .lpszClassName = "Keys" };
    RegisterClassA(&c);
    HWND w = CreateWindowA("Keys", "Keys", WS_OVERLAPPEDWINDOW, 100, 100, 400, 200, NULL, NULL, NULL, NULL);
    ShowWindow(w, SW_SHOW); SetFocus(w);
    MSG m;
    while (GetMessageA(&m, NULL, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageA(&m); }
    return 0;
}
