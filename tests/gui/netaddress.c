// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// shell32's network address control, and the balloon tip of an edit control, which it says an error with.

#define WIN32_LEAN_AND_MEAN
#define UNICODE
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <commctrl.h>
#include <iphlpapi.h>
#include <shellapi.h>
#include <stdio.h>

// mingw-w64 has it for some versions of Windows only.
typedef struct NET_ADDRESS_INFO_ {
    NET_ADDRESS_FORMAT Format;
    union {
        struct { WCHAR Address[256]; WCHAR Port[6]; } NamedAddress;
        SOCKADDR_IN Ipv4Address;
        SOCKADDR_IN6 Ipv6Address;
        SOCKADDR IpAddress;
    };
} NET_ADDRESS_INFO;

static int checks, failed;
#define CHECK(x) do { checks++; if (!(x)) { failed++; printf("  line %d: %s, last error %lu\n", __LINE__, #x, GetLastError()); } } while (0)

static int changes;
static LRESULT CALLBACK parent(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_COMMAND && HIWORD(w) == EN_CHANGE) changes++;
    return DefWindowProcW(h, m, w, l);
}
static HWND tip;
static BOOL CALLBACK find_tip(HWND h, LPARAM l) {
    wchar_t name[64];
    GetClassNameW(h, name, 64);
    if (!wcscmp(name, L"tooltips_class32") && IsWindowVisible(h)) tip = h;
    return TRUE;
}
static HWND shown_tip(void) { tip = NULL; EnumThreadWindows(GetCurrentThreadId(), find_tip, 0); return tip; }

int main(void) {
    WNDCLASSW c = { .lpfnWndProc = parent, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"Parent" }, known;
    RegisterClassW(&c);
    HWND top = CreateWindowExW(0, L"Parent", L"", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 100, 100, 400, 200, NULL, NULL, c.hInstance, NULL);
    CHECK(!CreateWindowExW(0, WC_NETADDRESS, L"", WS_CHILD, 0, 0, 10, 10, top, NULL, c.hInstance, NULL) && GetLastError() == ERROR_CANNOT_FIND_WND_CLASS);
    CHECK(InitNetworkAddressControl());
    CHECK(InitNetworkAddressControl());
    CHECK(GetClassInfoW(NULL, WC_NETADDRESS, &known));
    HWND h = CreateWindowExW(0, WC_NETADDRESS, L"10.1.2.3", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 10, 10, 200, 24, top, (HMENU)7, c.hInstance, NULL);
    CHECK(h);
    wchar_t text[64];
    CHECK(GetWindowTextW(h, text, 64) == 8 && !wcscmp(text, L"10.1.2.3"));

    NET_ADDRESS_INFO info;
    NC_ADDRESS a = { &info, 9, 9 };
    CHECK(NetAddr_SetAllowType(h, NET_STRING_ANY_ADDRESS) == S_OK && NetAddr_GetAllowType(h) == NET_STRING_ANY_ADDRESS);
    CHECK(NetAddr_GetAddress(h, &a) == S_OK && a.pAddrInfo == &info && info.Format == NET_ADDRESS_IPV4 && info.Ipv4Address.sin_addr.s_addr == htonl(0x0A010203) && a.PortNumber == 0 && a.PrefixLength == 255);
    // Each form that is let through, and one that isn't.
    static const struct { const wchar_t *text; DWORD allow; int good; NET_ADDRESS_FORMAT format; USHORT port; BYTE prefix; } all[] = {
        { L"10.0.0.1:8080", NET_STRING_IPV4_SERVICE, 1, NET_ADDRESS_IPV4, 8080, 255 }, { L"10.0.0.1:8080", NET_STRING_IPV4_ADDRESS, 0 },
        { L"10.0.0.0/8", NET_STRING_IPV4_NETWORK, 1, NET_ADDRESS_IPV4, 0, 8 }, { L"  fe80::1  ", NET_STRING_IPV6_ADDRESS, 1, NET_ADDRESS_IPV6, 0, 255 },
        { L"[::1]:443", NET_STRING_IPV6_SERVICE, 1, NET_ADDRESS_IPV6, 443, 255 }, { L"example.com", NET_STRING_NAMED_ADDRESS, 1, NET_ADDRESS_DNS_NAME, 0, 255 },
        { L"example.com", NET_STRING_IP_ADDRESS, 0 }, { L"10.0.0.256", NET_STRING_IPV4_ADDRESS, 0 }, { L"not an address", NET_STRING_ANY_ADDRESS, 0 },
    };
    for (unsigned i = 0; i < sizeof all / sizeof *all; i++) {
        SetWindowTextW(h, all[i].text);
        NetAddr_SetAllowType(h, all[i].allow);
        HRESULT r = NetAddr_GetAddress(h, &a);
        int good = all[i].good ? r == S_OK && info.Format == all[i].format && a.PortNumber == all[i].port && a.PrefixLength == all[i].prefix : FAILED(r);
        if (!good) printf("  %ls, %lx: %lx, format %d, port %u, prefix %u\n", all[i].text, all[i].allow, r, info.Format, a.PortNumber, a.PrefixLength);
        CHECK(good);
    }
    SetWindowTextW(h, L"");
    CHECK(NetAddr_GetAddress(h, &a) == S_FALSE);
    a.pAddrInfo = NULL;
    CHECK(NetAddr_GetAddress(h, &a) == E_INVALIDARG && NetAddr_GetAddress(h, NULL) == E_INVALIDARG);

    // It is an edit control in all else.
    changes = 0;
    SendMessageW(h, WM_CHAR, 'a', 1);
    SendMessageW(h, WM_CHAR, 'b', 1);
    CHECK(changes == 2 && GetWindowTextLengthW(h) == 2 && SendMessageW(h, EM_GETLINECOUNT, 0, 0) == 1);
    CHECK(!shown_tip());
    CHECK(NetAddr_DisplayErrorTip(h) == S_OK);
    HWND t = shown_tip();
    CHECK(t && GetWindow(t, GW_OWNER) == top);
    SendMessageW(h, WM_CHAR, 'c', 1);
    CHECK(!shown_tip());

    // An ordinary one's own tip.
    HWND e = CreateWindowExW(0, L"Edit", L"", WS_CHILD | WS_VISIBLE, 10, 50, 200, 24, top, NULL, c.hInstance, NULL);
    EDITBALLOONTIP b = { sizeof b, L"Title", L"Some words", TTI_INFO };
    CHECK(SendMessageW(e, EM_SHOWBALLOONTIP, 0, (LPARAM)&b) == TRUE && shown_tip());
    CHECK(SendMessageW(e, EM_HIDEBALLOONTIP, 0, 0) == TRUE && !shown_tip());
    DestroyWindow(top);
    printf("network address, %d bits: %d checks, %d failed\n", (int)(8 * sizeof(void *)), checks, failed);
    return failed != 0;
}
