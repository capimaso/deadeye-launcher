#!/usr/bin/env python3
# Desenha do zero as pinceladas e o fundo de couro do app em art/. Precisa do Pillow e do numpy.
# As duas fotos (historia.jpg e online.jpg) nao saem daqui: ver art/README.md.
import os
import numpy as np
from PIL import Image
O = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "art") + "/"

def brush(name, w, h, c, seed, rough=1.0):   # bordas irregulares, cerdas e tinta seca no fim do traco
    S = 2; r = np.random.default_rng(seed); w2, h2 = w * S, h * S; yy, xx = np.mgrid[0:h2, 0:w2]
    ln = lambda n, amp: np.interp(np.arange(w2), np.linspace(0, w2, n), r.uniform(-1, 1, n)) * amp
    top = h2 * .10 + ln(14, h2 * .035) + ln(90, h2 * .03 * rough) + ln(260, h2 * .02 * rough)
    bot = h2 * .90 + ln(14, h2 * .035) + ln(90, h2 * .03 * rough) + ln(260, h2 * .02 * rough)
    edge = lambda k: np.interp(np.arange(h2), np.linspace(0, h2, 26), r.uniform(0, 1, 26)) * h2 * k
    left, right = edge(.16), edge(.2)
    a = ((yy > top) & (yy < bot) & (xx > left[:, None] + 4) & (xx < w2 - right[:, None] - 4)).astype("float32")
    st = np.repeat(np.interp(np.arange(h2), np.linspace(0, h2, h2 // 5), r.uniform(0, 1, h2 // 5))[:, None], w2, 1)
    lg = np.asarray(Image.fromarray(r.uniform(0, 1, (h2 // 4, max(3, w2 // 160))).astype("float32")).resize((w2, h2), Image.BICUBIC))
    a *= 1 - np.clip((lg * .6 + st * .4 - .62) * 5, 0, 1) * np.clip((xx / w2 - .62) * 2.4, 0, 1) * .75
    rgb = np.clip(np.array(c)[None, None, :] * (.86 + .2 * (st * .45 + lg * .55))[..., None], 0, 255)
    Image.fromarray(np.dstack([rgb, a * 255]).astype("uint8")).resize((w, h), Image.LANCZOS).save(O + name, optimize=True)

def leather():
    L = lambda c, s: np.asarray(Image.fromarray(np.random.default_rng(s).uniform(-1, 1, (c, int(c * 1.8))).astype("float32")).resize((1280, 720), Image.BICUBIC))
    a = 1 + L(5, 1) * .12 + L(14, 2) * .07 + L(60, 3) * .03 + np.random.default_rng(1).normal(0, .05, (720, 1280))
    Image.fromarray(np.clip(np.array((23, 19, 16))[None, None] * a[..., None], 0, 255).astype("uint8")).save(O + "fundo.jpg", quality=84)

brush("tinta-vermelha.png", 900, 140, (160, 20, 18), 3); brush("tinta-osso.png", 900, 200, (228, 220, 203), 11, .8); leather()
