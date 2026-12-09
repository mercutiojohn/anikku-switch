#!/usr/bin/env python3
"""Ricompone i fotogrammi 1080p catturati a riquadri in un'unica immagine.

Ryujinx in modalita' docked rasterizza solo i primi 480 px di larghezza del framebuffer
(glClear arriva a fondo schermo, i triangoli no). La build POC_SCREENSHOT disegna quindi la
stessa scena 4 volte, traslata di 480 px in spazio dispositivo: ogni riquadro mostra la
striscia [480k, 480k+480) del fotogramma completo nelle SUE prime 480 colonne. Questa
script incolla quelle strisce: nessun pixel e' inventato, e' il render vero della UI.

Uso: stitch_tiles.py cattura-t0.rgba [altre catture...]
"""
import pathlib
import struct
import sys


def load(path):
    raw = pathlib.Path(path).read_bytes()
    w, h = struct.unpack("<II", raw[:8])
    return w, h, raw[8:]


def stitch(first):
    tiles = []
    i = 0
    while True:
        p = first.with_name(f"{first.stem.rsplit('-t', 1)[0]}-t{i}.rgba")
        if not p.exists():
            break
        tiles.append(load(p))
        i += 1
    if len(tiles) < 2:
        return None
    w, h, _ = tiles[0]
    band = w // len(tiles)
    out = bytearray()
    for y in range(h):
        row = bytearray()
        for k, (tw, th, px) in enumerate(tiles):
            if (tw, th) != (w, h):
                raise SystemExit(f"{first}: riquadri di dimensioni diverse")
            stride = tw * 4
            # la striscia utile e' sempre in testa: il ritaglio a 480 px e' fisso nel framebuffer
            row += px[y * stride: y * stride + band * 4]
        out += row
    return w, h, bytes(out)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit("uso: stitch_tiles.py cattura-t0.rgba [...]")
    for arg in sys.argv[1:]:
        src = pathlib.Path(arg)
        res = stitch(src)
        if res is None:
            print(f"{src}: nessun riquadro, niente da fare")
            continue
        w, h, px = res
        dst = src.with_name(src.stem.rsplit("-t", 1)[0] + ".rgba")
        dst.write_bytes(struct.pack("<II", w, h) + px)
        print(f"{dst}  {w}x{h}")
