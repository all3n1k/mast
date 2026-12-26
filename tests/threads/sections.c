// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A critical section that one thread enters and another leaves, as Allegro 5's conditions do: with nobody waiting and with a
// thread that waits, entered once, twice and three times. And one that nobody has, which leaving doesn't change.
#include <windows.h>
#include <stdio.h>

static CRITICAL_SECTION section;
static HANDLE taken, go;
static DWORD WINAPI takes(void *times) { for (INT_PTR i = (INT_PTR)times; i; i--) EnterCriticalSection(&section); SetEvent(taken); WaitForSingleObject(go, INFINITE); return 0; }
static DWORD WINAPI waits(void *x) { (void)x; EnterCriticalSection(&section); LeaveCriticalSection(&section); return 0; }
static DWORD WINAPI tries(void *x) { (void)x; BOOL got = TryEnterCriticalSection(&section); if (got) LeaveCriticalSection(&section); return got; }
static DWORD other(void) { DWORD got = 0; HANDLE t = CreateThread(NULL, 0, tries, NULL, 0, NULL); WaitForSingleObject(t, INFINITE); GetExitCodeThread(t, &got); CloseHandle(t); return got; }

int main(void) {
    int failed = 0;
    InitializeCriticalSection(&section);
    taken = CreateEventW(NULL, FALSE, FALSE, NULL); go = CreateEventW(NULL, FALSE, FALSE, NULL);
    for (int way = 0; way < 6; way++) {
        int times = 1 + way / 2, waiting = way & 1;
        HANDLE one = CreateThread(NULL, 0, takes, (void *)(INT_PTR)times, 0, NULL), two = NULL;
        WaitForSingleObject(taken, INFINITE);
        if (waiting) { two = CreateThread(NULL, 0, waits, NULL, 0, NULL); Sleep(100); }
        for (int i = 1; i < times; i++) LeaveCriticalSection(&section);
        if (other()) { printf("sections.c: way %d: free too early\n", way); failed++; }
        LeaveCriticalSection(&section);
        if (two && WaitForSingleObject(two, 5000)) { printf("sections.c: way %d: the thread that waits isn't woken\n", way); failed++; break; }
        if (!other()) { printf("sections.c: way %d: still taken\n", way); failed++; break; }
        SetEvent(go); WaitForSingleObject(one, INFINITE); CloseHandle(one); if (two) CloseHandle(two);
    }
    if (!failed) {
        LeaveCriticalSection(&section);
        EnterCriticalSection(&section);
        if (other()) { printf("sections.c: two have it after one leave too many\n"); failed++; }
        LeaveCriticalSection(&section);
        if (!other()) { printf("sections.c: still taken after one leave too many\n"); failed++; }
    }
    printf("sections: %d failed\n", failed);
    return failed != 0;
}
