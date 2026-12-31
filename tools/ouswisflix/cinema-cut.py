#!/usr/bin/env python3
# tools/ouswisflix/cinema-cut.py: the ornaments of Private Cinema's inner pages, cut from Majid's approved designs (his
# own pictures, 1344x756) and enlarged: the seal's ornate rim (its middle left open for the real country and date), the
# star's gold frame (its middle open for the real face), the gold map (its old flags, names, posters and arcs painted
# out), the reel, the film strips, the framed box's corner and the beam of light. Usage:
#   python3 tools/ouswisflix/cinema-cut.py <after-film design> <harvest design> <passport design>   -> assets/cinema/*.png
import os, sys
import numpy as np
from PIL import Image, ImageFilter

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "assets", "cinema")
K = 1920 / 1344 * 1.5  # (the TV's size, and a little more for the frame's sharpness)

def big(im):
    im = im.resize((int(im.width * K), int(im.height * K)), Image.LANCZOS)
    return im.filter(ImageFilter.UnsharpMask(radius=2, percent=70, threshold=2))

def lum(a): return a[..., 0] * 0.3 + a[..., 1] * 0.59 + a[..., 2] * 0.11

def ring_cut(src, cx, cy, rin, rout, rfar, name):
    """a ring kept (rin..rout), its ornaments beyond it kept where bright (rout..rfar), the rest transparent"""
    box = (cx - rfar, cy - rfar, cx + rfar, cy + rfar); im = big(src.crop(box).convert("RGB")); a = np.asarray(im, float)
    h, w = a.shape[:2]; y, x = np.mgrid[0:h, 0:w]; r = np.hypot(x - w / 2, y - h / 2) / K
    L = lum(a); al = np.zeros((h, w))
    al[(r >= rin) & (r <= rout)] = 1
    out = (r > rout) & (r <= rfar); al[out] = np.clip((L[out] - 70) / 60, 0, 1)
    al = np.asarray(Image.fromarray((al * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2)), float) / 255
    edge = (r >= rin) & (r < rin + 2); al[edge] *= 0.6
    Image.fromarray(np.dstack([a, al * 255]).astype(np.uint8), "RGBA").save(os.path.join(OUT, name), optimize=True)

def glow_cut(src, box, name, lo=40, hi=110):
    """a piece kept by its brightness (gold or light on a dark ground), to lay over any ground"""
    im = big(src.crop(box).convert("RGB")); a = np.asarray(im, float); al = np.clip((lum(a) - lo) / (hi - lo), 0, 1)
    Image.fromarray(np.dstack([a, al * 255]).astype(np.uint8), "RGBA").save(os.path.join(OUT, name), optimize=True)

def plain_cut(src, box, name):
    big(src.crop(box).convert("RGB")).save(os.path.join(OUT, name), optimize=True)

def map_cut(src, box, name):
    """the gold map with the old flags, names, posters and arcs painted out (bright or coloured spots filled from around them)"""
    a = np.asarray(src.crop(box).convert("RGB"), float); L = lum(a)
    mx, mn = a.max(axis=2), a.min(axis=2); sat = (mx - mn) / (mx + 1)
    hue_off = (a[..., 2] > a[..., 1] + 6) | (a[..., 0] > a[..., 1] * 1.6)   # (blue, white-blue or red: never the map's gold)
    m = (L > 150) | ((sat > 0.45) & hue_off) | ((a[..., 2] > 120) & (sat < 0.2))
    mk = Image.fromarray((m * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(5)); m = np.asarray(mk) > 0
    f = a.copy()
    for _ in range(60):  # (filled from around: the hole blurred in from its edges, again and again)
        b = np.asarray(Image.fromarray(f.astype(np.uint8)).filter(ImageFilter.BoxBlur(3)), float); f[m] = b[m]
    im = big(Image.fromarray(f.astype(np.uint8))); fa = np.asarray(im, float)
    al = np.clip((lum(fa) - 34) / 50, 0, 1)
    Image.fromarray(np.dstack([fa, al * 255]).astype(np.uint8), "RGBA").save(os.path.join(OUT, name), optimize=True)

if __name__ == "__main__":
    after, harvest, passport = (Image.open(p) for p in sys.argv[1:4])
    ring_cut(after, 243, 278, 93, 138, 140, "seal-rim.png")          # the seal: its rim and ornate band; the middle open
    ring_cut(harvest, 578, 545, 65, 77, 92, "star-frame.png")        # the star's frame: the face open
    map_cut(harvest, (86, 468, 432, 612), "map-gold.png")
    glow_cut(harvest, (500, 255, 656, 382), "reel-gold.png")
    plain_cut(harvest, (57, 229, 150, 404), "strip-a.png"); plain_cut(harvest, (372, 268, 453, 404), "strip-b.png")
    glow_cut(after, (549, 256, 604, 300), "corner-gold.png", 50, 120)
    glow_cut(passport, (300, 78, 720, 178), "beam.png", 30, 120)
    print("cut:", ", ".join(sorted(f for f in os.listdir(OUT) if f.endswith(".png"))))
