// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// Thread variables that a program reads from the TEB by gs itself, as the code that Mono makes does: the first 64 of TlsAlloc, in the
// first thread, in others, and once another thread gave the index back.
#include <windows.h>
#include <intrin.h>
#include <stdio.h>

static int wrong;
static DWORD at;
static HANDLE set, cleared;
static void is(const char *what, int good) { if (!good) { wrong++; printf("  wrong: %s\n", what); } }
static UINT64 by_gs(DWORD i) { return __readgsqword(0x1480 + 8 * i); }
static UINT64 by_address(DWORD i) { return *(UINT64 *)(__readgsqword(0x30) + 0x1480 + 8 * i); }
static int both(DWORD i, UINT64 v) { return by_gs(i) == v && by_address(i) == v && (UINT64)TlsGetValue(i) == v; }
static DWORD WINAPI other(void *p) {
    UINT64 mine = (UINT64)p;
    is("a new thread's are empty", both(at, 0));
    for (int n = 0; n < 20000; n++) { TlsSetValue(at, (void *)(mine + n)); if (!both(at, mine + n)) { is("in another thread", 0); break; } if (!(n & 1023)) Sleep(0); }
    ReleaseSemaphore(set, 1, NULL);
    WaitForSingleObject(cleared, INFINITE);
    is("cleared by another thread", both(at, 0));
    return 0;
}
int main(void) {
    DWORD taken[64];
    int n = 0;
    while (n < 64) { DWORD i = TlsAlloc(); if (i >= 64) { TlsFree(i); break; } taken[n++] = i; }
    is("some of the first 64", n > 8);
    for (int i = 0; i < n; i++) TlsSetValue(taken[i], (void *)(UINT64)(0x1000 + i));
    for (int i = 0; i < n; i++) if (!both(taken[i], 0x1000 + i)) { is("in the first thread", 0); break; }
    at = taken[n / 2];
    set = CreateSemaphoreW(NULL, 0, 8, NULL);
    cleared = CreateEventW(NULL, TRUE, FALSE, NULL);
    // Twice, as the Mac gives a thread the memory of one that ended.
    for (int round = 0; round < 2; round++) {
        HANDLE t[8];
        ResetEvent(cleared);
        for (int i = 0; i < 8; i++) t[i] = CreateThread(NULL, 0, other, (void *)(UINT64)((i + 1) * 0x100000), 0, NULL);
        for (int i = 0; i < 8; i++) WaitForSingleObject(set, INFINITE);
        TlsFree(at);
        DWORD again = TlsAlloc();
        is("the same index again", again == at);
        SetEvent(cleared);
        WaitForMultipleObjects(8, t, TRUE, INFINITE);
        for (int i = 0; i < 8; i++) CloseHandle(t[i]);
    }
    is("and here", both(at, 0) && both(taken[0], 0x1000));
    printf("slots: %d wrong\n", wrong);
    return wrong != 0;
}
