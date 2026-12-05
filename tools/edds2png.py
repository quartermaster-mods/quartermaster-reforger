#!/usr/bin/env python3
"""Convert an Enfusion .edds (DDS + ENF1 mip table, COPY/LZ4 blocks) to PNG, top mip only.

Usage: tools/edds2png.py input.edds output.png

Get a game texture first with the enfusion CLI (enfusion cat --path <path> <pak> > file.edds). BC4/BC7 decoding
comes from Pillow; the LZ4 blocks are chained (one output window), so a match may reach into earlier blocks.
"""
import io
import struct
import sys

from PIL import Image


def lz4_block(src, out, window_start):
    """Decode one LZ4 block from src, appending to out (chained: matches may reach into earlier output)."""
    i = 0
    n = len(src)
    while i < n:
        token = src[i]
        i += 1
        lit = token >> 4
        if lit == 15:
            while True:
                b = src[i]
                i += 1
                lit += b
                if b != 255:
                    break
        out += src[i:i + lit]
        i += lit
        if i >= n:
            break
        offset = src[i] | (src[i + 1] << 8)
        i += 2
        mlen = token & 15
        if mlen == 15:
            while True:
                b = src[i]
                i += 1
                mlen += b
                if b != 255:
                    break
        mlen += 4
        start = len(out) - offset
        if offset <= 0 or start < window_start:
            raise ValueError("bad match offset")
        for k in range(mlen):
            out.append(out[start + k])


def lz4_mip(data):
    size = struct.unpack_from('<I', data, 0)[0]
    out = bytearray()
    o = 4
    while o < len(data):
        header = struct.unpack_from('<I', data, o)[0]
        o += 4
        csize = header & 0xFFFFFF
        last = header >> 31
        lz4_block(data[o:o + csize], out, 0)
        o += csize
        if last:
            break
    if len(out) != size:
        raise ValueError(f"decompressed {len(out)} bytes, expected {size}")
    return bytes(out)


def main():
    src, dst = sys.argv[1], sys.argv[2]
    b = open(src, 'rb').read()
    height, width = struct.unpack_from('<II', b, 12)
    mips = struct.unpack_from('<I', b, 28)[0]
    table = [(b[148 + 8 * i:152 + 8 * i], struct.unpack_from('<I', b, 152 + 8 * i)[0]) for i in range(mips)]
    o = 148 + 8 * mips
    blobs = []
    for tag, size in table:
        blobs.append((tag, b[o:o + size]))
        o += size
    tag, top = blobs[-1]  # the table runs from the smallest mip to the full size
    pixels = lz4_mip(top) if tag == b'LZ4 ' else top

    # Plain DDS: same header and DX10 block, one mip, no ENF1 marker
    header = bytearray(b[:148])
    struct.pack_into('<I', header, 8, struct.unpack_from('<I', header, 8)[0] & ~0x20000)  # no MIPMAPCOUNT flag
    struct.pack_into('<I', header, 28, 1)
    header[32:36] = b'\0\0\0\0'
    struct.pack_into('<I', header, 20, len(pixels))
    image = Image.open(io.BytesIO(bytes(header) + pixels))
    image.load()
    image.save(dst)
    print(f"{src}: {width}x{height}, {mips} mips, {image.mode} -> {dst}")


if __name__ == '__main__':
    main()
