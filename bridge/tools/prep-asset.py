#!/usr/bin/env python3
"""Normaliza una imagen/gif a formato compatible con el CYD.

El firmware decodifica JPEG con TJpg_Decoder (solo BASELINE, no progresivo) a
escala fija, y GIF con AnimatedGIF. Una imagen exportada por un editor/celular
suele ser JPEG progresivo y/o de dimensiones grandes → el CYD no la dibuja y el
widget queda en blanco. Este script la reescribe como JPEG baseline RGB (o GIF
compatible) escalada para caber, lista para subir por la web del CYD.

Uso:
  python3 prep-asset.py entrada.png [-o salida.jpg] [--max 240]
  python3 prep-asset.py animacion.gif           # mantiene la animación
  python3 prep-asset.py --selftest              # verifica el propio script
"""
import sys
from PIL import Image, ImageSequence

DEFAULT_MAX = 240  # cabe en la pantalla 320x240; pasá --max = tamaño de tu widget


def is_animated_gif(im):
    return getattr(im, "is_animated", False) and getattr(im, "n_frames", 1) > 1


def prep_jpeg(im, out, max_side):
    im = im.convert("RGB")
    im.thumbnail((max_side, max_side))
    # progressive=False → baseline, lo único que TJpg_Decoder sabe leer
    im.save(out, format="JPEG", quality=85, progressive=False, optimize=True)
    return im.size


SCREEN_BG = (13, 17, 23)  # fondo de la pantalla del CYD (renderWidgets fillScreen)


def prep_gif(im, out, max_side, bg=SCREEN_BG):
    # El renderer del CYD maneja mal transparencia + disposal (pinta el color de fondo
    # del propio GIF). Como la pantalla es siempre oscura, aplanamos el gif sobre ese
    # color: queda opaco y en la pantalla se funde como si fuera transparente.
    frames, durations = [], []
    for frame in ImageSequence.Iterator(im):
        rgba = frame.convert("RGBA")           # compone el frame y conserva el alpha
        rgba.thumbnail((max_side, max_side))
        durations.append(frame.info.get("duration", 100))
        flat = Image.new("RGB", rgba.size, bg)
        flat.paste(rgba, (0, 0), rgba)          # aplana sobre el fondo de pantalla
        frames.append(flat.convert("P", palette=Image.ADAPTIVE))
    frames[0].save(out, format="GIF", save_all=True, append_images=frames[1:],
                   loop=im.info.get("loop", 0), duration=durations, disposal=1,
                   interlace=False)
    return frames[0].size


def prep(inp, out=None, max_side=DEFAULT_MAX):
    im = Image.open(inp)
    animated = is_animated_gif(im)
    if out is None:
        base = inp.rsplit(".", 1)[0]
        out = base + (".gif" if animated else ".jpg")
    size = prep_gif(im, out, max_side) if animated else prep_jpeg(im, out, max_side)
    return out, size, animated


def selftest():
    import io, tempfile, os
    # JPEG progresivo y grande = el caso que rompe el CYD
    src = Image.new("RGB", (800, 600), (200, 40, 40))
    prog = os.path.join(tempfile.mkdtemp(), "prog.jpg")
    src.save(prog, format="JPEG", progressive=True)
    assert b"\xff\xc2" in open(prog, "rb").read(), "el fixture debía ser progresivo"

    out, size, _ = prep(prog)
    data = open(out, "rb").read()
    assert b"\xff\xc0" in data and b"\xff\xc2" not in data, "la salida debe ser baseline"
    assert max(size) <= DEFAULT_MAX, f"la salida no fue escalada: {size}"
    print(f"selftest OK: progresivo 800x600 → baseline {size[0]}x{size[1]}, {len(data)} bytes")


def main(argv):
    if "--selftest" in argv:
        selftest(); return 0
    if not argv:
        print(__doc__); return 1
    inp = argv[0]
    out = None
    max_side = DEFAULT_MAX
    i = 1
    while i < len(argv):
        if argv[i] in ("-o", "--max") and i + 1 >= len(argv):
            print(f"falta el valor para {argv[i]} (ej: --max 64)"); return 1
        if argv[i] == "-o": out = argv[i + 1]; i += 2
        elif argv[i] == "--max":
            try: max_side = int(argv[i + 1])
            except ValueError: print("--max debe ser un número (ej: --max 64)"); return 1
            i += 2
        else: i += 1
    out, size, animated = prep(inp, out, max_side)
    kind = "GIF animado" if animated else "JPEG baseline"
    print(f"listo: {out}  ({kind}, {size[0]}x{size[1]}). Subilo por la web del CYD.")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
