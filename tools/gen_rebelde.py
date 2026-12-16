#!/usr/bin/env python3
"""El Rebelde del Acordeón: 8 cuadros animados (un compás) a partir de un solo dibujo, assets/rebelde/rebelde.png.

El dibujo no se redibuja: el fuelle se estira y se cierra (el lado derecho del acordeón y la mano lo siguen), la cabeza
se mece (para atrás en los tiempos 1 y 3, el giro se desvanece hacia el cuello) y el cuerpo baja un poco en cada tiempo
(las piernas se doblan, los pies quedan). Escribe en assets/gfx/ (84 x 120, máscaras en gris):
  rebelde_ac_0..7    el acordeón     \
  rebelde_fl_0..7    flores, botones  > las capas: en el modo de color REBELDE (cumbia_ui.c) cada una con su color,
  rebelde_za_0..7    los zapatos     /  en los demás todas con el mismo
  rebelde_cu_0..7    el cuerpo, la cara y las manos (van encima del acordeón)

    python3 tools/gen_rebelde.py
"""
from pathlib import Path

import cv2
import numpy as np
from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
SRC = np.array(Image.open(ROOT / "assets/rebelde/rebelde.png").convert("L")).astype(np.float32)
SRC = np.where(SRC > 110, 255.0, 0.0)
H, W = SRC.shape
YY, XX = np.mgrid[0:H, 0:W].astype(np.float32)

# lo que se mueve con el fuelle: del pliegue izquierdo (x 600) a la derecha, con la mano derecha
MR = (XX >= 600) & (YY >= 292) & (((XX < 690) & (YY < 608)) | ((XX >= 690) & (YY < 632)))
# la cabeza: gira completa arriba, el giro se desvanece hacia el cuello
WH = (np.clip((300 - YY) / 70.0, 0, 1) * np.clip((XX - 330) / 30.0, 0, 1) * np.clip((650 - XX) / 30.0, 0, 1) * (~MR)).astype(np.float32)

# las capas de color
ACC = (XX >= 432) & (XX < 840) & (YY >= 292) & (YY < 632)
HANDS = ((XX >= 436) & (XX < 502) & (YY >= 432) & (YY < 530)) | \
        ((((XX - 815) ** 2 / 68 ** 2 + (YY - 475) ** 2 / 82 ** 2) < 1) & (YY >= 412))
ACC &= ~HANDS
FLW = np.zeros_like(ACC)
for cx, cy, r in [(408, 378, 48), (282, 418, 50), (385, 628, 52), (462, 722, 50), (618, 658, 52)]:
    FLW |= ((XX - cx) ** 2 + (YY - cy) ** 2) < r * r
FLW = (FLW & ~ACC) | ((XX >= 505) & (XX < 540) & (YY >= 600) & (YY < 740))
SHOES = YY >= 1300
LAYERS = {"ac": ACC, "fl": FLW, "za": SHOES}
LAYERS["cu"] = ~(ACC | FLW | SHOES)


def headwarp(img, ang):
    a = np.deg2rad(ang) * WH
    cx, cy = 495.0, 292.0
    dx, dy = XX - cx, YY - cy
    mx = (cx + dx * np.cos(a) - dy * np.sin(a)).astype(np.float32)
    my = (cy + dx * np.sin(a) + dy * np.cos(a)).astype(np.float32)
    return cv2.remap(img.astype(np.float32), mx, my, cv2.INTER_CUBIC)


def frame(src, k):
    s = 0.97 + 0.15 * np.sin(2 * np.pi * k / 8.0)       # el fuelle: abre y cierra una vez por compás
    ang = 5 if k % 4 == 0 else (-1.5 if k % 4 == 2 else 1.5)
    bob = 10 if k % 2 == 0 else 0                        # el cuerpo baja en cada tiempo
    right = np.where(MR, src, 0)
    base = np.where(MR, 0, src)
    R = np.zeros_like(src)
    nw = int(round(160 * s))
    bel = np.array(Image.fromarray(right[:, 600:760].astype(np.uint8)).resize((nw, H), Image.BICUBIC)).astype(np.float32)
    R[:, 600:600 + nw] = np.maximum(R[:, 600:600 + nw], bel)
    x0 = 760 + nw - 160
    rest = right[:, 760:]
    w = min(W - x0, rest.shape[1])
    R[:, x0:x0 + w] = np.maximum(R[:, x0:x0 + w], rest[:, :w])
    up = np.maximum(np.where(YY < 760, headwarp(base, ang), 0), R)
    out = np.zeros_like(src)
    out[bob:760 + bob] = up[:760]
    legs = np.array(Image.fromarray(src[760:1410].astype(np.uint8)).resize((W, 650 - bob), Image.BICUBIC)).astype(np.float32)
    out[760 + bob:1410] = np.maximum(out[760 + bob:1410], legs)
    return np.clip(out, 0, 255)


def small(f, grow):
    im = Image.fromarray(f.astype(np.uint8)).crop((180, 10, 910, 1420)).filter(ImageFilter.MaxFilter(grow))
    w = round(im.width * 120 / im.height)
    c = Image.new("L", (84, 120), 0)
    c.paste(im.resize((w, 120), Image.LANCZOS), ((84 - w) // 2, 0))
    return np.array(c)


def main():
    out = ROOT / "assets/gfx"
    lay = {n: [small(frame(np.where(m, SRC, 0), k), 7 if n == "ac" else 11) for k in range(8)] for n, m in LAYERS.items()}
    for k in range(8):
        for n in LAYERS:
            Image.fromarray(lay[n][k]).save(out / f"rebelde_{n}_{k}.png")
    print("rebelde: 8 cuadros, 4 capas")


if __name__ == "__main__":
    main()
