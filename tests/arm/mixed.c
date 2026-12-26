// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only

// mixed.c: a program whose load configuration, which tests/arm/mixed.py puts into its headers, says or doesn't say that it has ARM64
// code too, as ARM64EC files do. With an argument it loads that DLL, which is this same file built as one.

#include <windows.h>
#include <stdio.h>

// IMAGE_LOAD_CONFIG_DIRECTORY64 as far as CHPEMetadataPointer, 200. The words before it are how mixed.py finds it.
__declspec(dllexport) const struct { char mark[16]; DWORD size, other[49]; ULONGLONG metadata, after[8]; } configuration = { "Mast mixed file", 320, { 0 }, 0, { 0 } };

int main(int argc, char **argv) {
    if (argc < 2) { printf("it ran %d\n", configuration.mark[0]); return 0; }
    HMODULE m = LoadLibraryA(argv[1]);
    printf("loaded %d, error %lu\n", m != 0, m ? 0 : GetLastError());
    return 0;
}
