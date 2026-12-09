#!/usr/bin/env python3
"""Converte le catture .rgba della build POC_SCREENSHOT in PNG.

Formato del file: uint32 larghezza, uint32 altezza (little endian), poi i pixel RGBA
riga per riga dall'alto in basso. Nessuna dipendenza esterna: solo zlib della libreria standard.
"""
import pathlib
import struct
import sys
import zlib


def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)


def convert(src, dst):
    raw = pathlib.Path(src).read_bytes()
    w, h = struct.unpack("<II", raw[:8])
    px = raw[8:]
    if len(px) < w * h * 4:
        raise SystemExit(f"{src}: attesi {w * h * 4} byte di pixel, trovati {len(px)}")
    stride = w * 4
    rows = b"".join(b"\x00" + px[y * stride:(y + 1) * stride] for y in range(h))
    png = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(rows, 6))
        + chunk(b"IEND", b"")
    )
    pathlib.Path(dst).write_bytes(png)
    print(f"{dst}  {w}x{h}")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit("uso: rgba2png.py cattura.rgba [...]")
    for p in sys.argv[1:]:
        convert(p, str(pathlib.Path(p).with_suffix(".png")))
