# Copyright 2026 MetalSharp
# SPDX-License-Identifier: AGPL-3.0-only

# mixed.py FROM TO POINTER: puts mixed.c's load configuration into the data directories of its file, with POINTER as its CHPEMetadataPointer.
import struct, sys

data = bytearray(open(sys.argv[1], "rb").read())
place = data.index(b"Mast mixed file\0") + 16
nt = struct.unpack_from("<I", data, 60)[0]
sections, optional = struct.unpack_from("<H", data, nt + 6)[0], struct.unpack_from("<H", data, nt + 20)[0]
for i in range(sections):
    at, raw, start = struct.unpack_from("<III", data, nt + 24 + optional + 40 * i + 12)
    if start <= place < start + raw:
        struct.pack_into("<II", data, nt + 24 + 112 + 8 * 10, at + place - start, 320)
struct.pack_into("<Q", data, place + 200, int(sys.argv[3], 0))
open(sys.argv[2], "wb").write(data)
