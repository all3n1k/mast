// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// qsort and bsearch, which run in the program and call it back: the order, elements of all sizes, what a comparison may do other
// than return, and seven threads that sort at once, as a sound library does while a game starts.

#include <windows.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int all, wrong;
#define CHECK(c) do { all++; if (!(c)) { wrong++; printf("sorts: line %d: %s\n", __LINE__, #c); } } while (0)

typedef void (__cdecl *SortS)(void *, size_t, size_t, int (__cdecl *)(void *, const void *, const void *), void *);
typedef void *(__cdecl *SearchS)(const void *, const void *, size_t, size_t, int (__cdecl *)(void *, const void *, const void *), void *);

static size_t width;
static unsigned long calls;
static unsigned key(const void *a) { unsigned v = 0; memcpy(&v, a, width < 4 ? width : 4); return v; }
static int __cdecl by_key(const void *a, const void *b) { unsigned x = key(a), y = key(b); return x < y ? -1 : x > y; }
static int __cdecl by_context(void *c, const void *a, const void *b) { ++*(unsigned long *)c; return -by_key(a, b); }
static unsigned next(unsigned *s) { *s = *s * 1664525 + 1013904223; return *s >> 8; }

// Whether what is there is in order and the same elements, whose bytes after the key follow from it.
static int right(const unsigned char *p, size_t n, unsigned sum, int down) {
    unsigned s = 0;
    for (size_t i = 0; i < n; i++) {
        const unsigned char *e = p + i * width;
        if (i && (down ? key(e - width) < key(e) : key(e - width) > key(e))) return 0;
        for (size_t k = 4; k < width; k++) if (e[k] != (unsigned char)(e[k & 3] + k)) return 0;
        s += key(e);
    }
    return s == sum;
}
static unsigned fill(unsigned char *p, size_t n, unsigned range) {
    unsigned s = (unsigned)n * 7 + (unsigned)width, sum = 0;
    for (size_t i = 0; i < n; i++) {
        unsigned v = next(&s) % range;
        unsigned char *e = p + i * width;
        memcpy(e, &v, width < 4 ? width : 4);
        for (size_t k = 4; k < width; k++) e[k] = (unsigned char)(e[k & 3] + k);
        sum += key(e);
    }
    return sum;
}

static jmp_buf out;
static int __cdecl jumps(const void *a, const void *b) { if (++calls == 50) longjmp(out, 7); return by_key(a, b); }
#ifdef _WIN64
static int __cdecl raises(const void *a, const void *b) { if (++calls == 50) RaiseException(0xE0001234, 0, 0, 0); return by_key(a, b); }
static int seen;
// The unwinder goes from the comparison through the sort to this program's own function that called it.
static LONG CALLBACK frames(EXCEPTION_POINTERS *e) {
    if (e->ExceptionRecord->ExceptionCode != 0xE0001234) return EXCEPTION_CONTINUE_SEARCH;
    CONTEXT c = *e->ContextRecord;
    HMODULE us = GetModuleHandleA(0);
    int inside = 0;
    for (int i = 0; i < 12 && c.Rip; i++) {
        DWORD64 base = 0, frame;
        void *data;
        RUNTIME_FUNCTION *f = RtlLookupFunctionEntry(c.Rip, &base, 0);
        if (base && base != (DWORD64)us && f && inside == 1) inside = 2;             // the sort, which has unwind data
        if (base == (DWORD64)us) { if (inside == 0) inside = 1; else if (inside == 2) { inside = 3; break; } }
        if (!f) { c.Rip = *(DWORD64 *)c.Rsp; c.Rsp += 8; continue; }
        RtlVirtualUnwind(0, base, c.Rip, f, &c, &data, &frame, 0);
    }
    seen = inside == 3;
    return EXCEPTION_CONTINUE_EXECUTION;
}
#endif

static DWORD CALLBACK sorter(void *arg) {
    double *v = malloc(8192 * 8);
    unsigned s = (unsigned)(size_t)arg;
    int bad = 0;
    for (int turn = 0; turn < 3; turn++) {
        extern int __cdecl by_double(const void *, const void *);
        for (int i = 0; i < 8192; i++) v[i] = next(&s) / 3.0;
        qsort(v, 8192, 8, by_double);
        for (int i = 1; i < 8192; i++) bad += v[i - 1] > v[i];
    }
    free(v);
    return bad;
}
int __cdecl by_double(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }

int main(void) {
    static unsigned char p[600 * 40];
    static const size_t counts[] = {0, 1, 2, 3, 4, 7, 16, 33, 100, 600}, widths[] = {1, 2, 4, 5, 8, 12, 16, 24, 31, 40};
    for (const char *const *dll = (const char *const[]){"msvcrt.dll", "ucrtbase.dll", 0}; *dll; dll++) {
        HMODULE m = LoadLibraryA(*dll);
        void (__cdecl *sort)(void *, size_t, size_t, int (__cdecl *)(const void *, const void *)) = (void *)GetProcAddress(m, "qsort");
        void *(__cdecl *find)(const void *, const void *, size_t, size_t, int (__cdecl *)(const void *, const void *)) = (void *)GetProcAddress(m, "bsearch");
        SortS sort_s = (SortS)(void *)GetProcAddress(m, "qsort_s");
        SearchS find_s = (SearchS)(void *)GetProcAddress(m, "bsearch_s");
        CHECK(sort && find && sort_s && find_s);
        if (!sort || !find || !sort_s || !find_s) continue;
        for (int w = 0; w < 10; w++) for (int c = 0; c < 10; c++) {
            width = widths[w];
            size_t n = counts[c];
            unsigned sum = fill(p, n, 200);
            sort(p, n, width, by_key);
            CHECK(right(p, n, sum, 0));
            int found = 1;
            for (size_t i = 0; i < n; i++) { unsigned char *e = find(p + i * width, p, n, width, by_key); found &= e && (e - p) % width == 0 && key(e) == key(p + i * width); }
            CHECK(found);
            unsigned char high[40];
            memset(high, 255, sizeof high);
            CHECK(!find(high, p, n, width, by_key));
            unsigned long told = 0;
            sum = fill(p, n, 200);
            sort_s(p, n, width, by_context, &told);
            CHECK(right(p, n, sum, 1) && (n > 1) == (told != 0));
            told = 0;
            CHECK(n == 0 || key(find_s(p, p, n, width, by_context, &told)) == key(p));
            CHECK(n == 0 || told);
        }
        width = 4;
        fill(p, 600, 1000);
        calls = 0;
        volatile int kept = 11;
        if (!setjmp(out)) { kept = 12; sort(p, 600, 4, jumps); CHECK(!"it came back"); }
        CHECK(kept == 12 && calls == 50);
#ifdef _WIN64
        void *handler = AddVectoredExceptionHandler(1, frames);
        unsigned sum = fill(p, 600, 1000);
        calls = 0; seen = 0;
        sort(p, 600, 4, raises);
        CHECK(seen);
        CHECK(right(p, 600, sum, 0));
        RemoveVectoredExceptionHandler(handler);
#endif
    }
    HANDLE t[7];
    DWORD from = GetTickCount(), one, code;
    sorter((void *)1);
    one = GetTickCount() - from;
    from = GetTickCount();
    for (int i = 0; i < 7; i++) t[i] = CreateThread(0, 0, sorter, (void *)(size_t)(i + 2), 0, 0);
    for (int i = 0; i < 7; i++) { WaitForSingleObject(t[i], INFINITE); GetExitCodeThread(t[i], &code); CHECK(!code); }
    from = GetTickCount() - from;
    printf("sorts: %lu ms for one thread, %lu ms for each of seven at once\n", one, from);
#ifdef _WIN64
    CHECK(from < 4 * one + 100);    // they don't take turns, which a 32-bit program's still do
#endif
    printf("sorts: %d of %d right\n", all - wrong, all);
    return wrong != 0;
}
