#!/usr/bin/env python3
"""Draws everything pictorial: data/bg.bin (the interface's backdrop), the icon,
the banner and its sound. Original artwork: a pale moon behind glass."""
import math, struct, wave
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

NAVY, ICE, RED, WHITE = (31, 58, 86), (111, 182, 230), (216, 50, 63), (255, 255, 255)
FONT = "/usr/share/fonts/truetype/ibm-plex/IBMPlexSansCondensed-%s.ttf"

def backdrop(w, h, moon, r):
    """Cold morning sky, a large moon and two sheets of light."""
    y = np.linspace(0, 1, h)[:, None, None]
    im = np.array([226, 239, 248.]) * (1 - y) + np.array([150, 192, 224.]) * y
    im = np.repeat(im, w, axis=1)
    yy, xx = np.mgrid[0:h, 0:w]
    d = np.hypot(xx - moon[0], yy - moon[1])
    glow = np.exp(-np.maximum(d - r, 0) / (r * .55))[..., None] * .55
    im = im * (1 - glow) + 255 * glow
    disc = np.clip(r - d + .5, 0, 1)[..., None]
    rng = np.random.default_rng(0)
    sea = Image.fromarray((rng.random((9, 9)) * 255).astype("uint8")).resize((w, h), Image.BICUBIC)
    sea = np.asarray(sea.filter(ImageFilter.GaussianBlur(r / 9)), float)[..., None] / 255
    face = np.array([249, 252, 254.]) - (sea ** 2) * np.array([44, 28, 16.])
    im = im * (1 - disc) + face * disc
    for off, wd, a in ((.30, .16, .20), (.62, .05, .26)):            # light sliding over glass
        t = (xx + yy * .55) / w
        s = np.clip(1 - np.abs(t - off - .28) / wd, 0, 1)[..., None] ** 1.5 * a
        im = im * (1 - s) + 255 * s
    return np.clip(im, 0, 255)

def rgb565(im):
    b = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16
    t = np.tile(b, (im.shape[0] // 4, im.shape[1] // 4))
    q = lambda c, n: np.clip(np.floor(im[..., c] / 255 * n + t), 0, n).astype(np.uint16)
    return q(0, 31) << 11 | q(1, 63) << 5 | q(2, 31)

def glass(im, box, r):
    """A frosted pane: what is behind it blurred, lighter, with a bright upper rim."""
    S = 4
    m = Image.new("L", (im.width * S, im.height * S)); d = ImageDraw.Draw(m)
    d.rounded_rectangle([c * S for c in box], r * S, fill=255)
    m = m.resize(im.size, Image.LANCZOS)
    pane = Image.blend(im.filter(ImageFilter.GaussianBlur(r / 2)), Image.new("RGB", im.size, WHITE), .42)
    out = Image.composite(pane, im, m)
    rim = Image.new("L", (im.width * S, im.height * S)); d = ImageDraw.Draw(rim)
    d.rounded_rectangle([c * S for c in box], r * S, outline=255, width=max(S, int(r * S / 9)))
    fade = Image.linear_gradient("L").resize(im.size).point(lambda v: 235 - v * 3 // 4)
    rim = Image.fromarray((np.asarray(rim.resize(im.size, Image.LANCZOS), float) * np.asarray(fade) / 255).astype("uint8"))
    return Image.composite(Image.new("RGB", im.size, WHITE), out, rim)

def lens(im, cx, cy, r):
    S = 4
    L = Image.new("RGBA", (im.width * S, im.height * S)); d = ImageDraw.Draw(L)
    e = lambda k, c, dx=0, dy=0: d.ellipse([(cx + dx*r - k*r) * S, (cy + dy*r - k*r) * S, (cx + dx*r + k*r) * S, (cy + dy*r + k*r) * S], fill=c)
    e(1, NAVY + (255,)); e(.86, (58, 104, 146, 255)); e(.62, (150, 22, 36, 255)); e(.52, RED + (255,)); e(.24, (70, 8, 18, 255))
    e(.13, (255, 255, 255, 235), -.26, -.28)
    im.paste(L.resize(im.size, Image.LANCZOS), (0, 0), L.resize(im.size, Image.LANCZOS))

bg = rgb565(backdrop(320, 240, (246, 60), 74))
bg.T[:, ::-1].astype("<u2").tofile("data/bg.bin")                    # columns first, bottom row first

K = 8
im = Image.fromarray(backdrop(48*K, 48*K, (33*K, 14*K), 15*K).astype("uint8"))
im = glass(im, (6*K, 11*K, 42*K, 38*K), 7*K)
lens(im, 24*K, 24.5*K, 9.5*K)
im.resize((48, 48), Image.LANCZOS).save("meta/icon.png")

im = Image.fromarray(backdrop(1024, 512, (822, 130), 176).astype("uint8"))
im = glass(im, (50, 112, 974, 400), 56)
lens(im, 196, 256, 96)
d = ImageDraw.Draw(im)
d.text((336, 146), "KvC", font=ImageFont.truetype(FONT % "SemiBold", 78), fill=RED)
d.text((334, 222), "Moonglass", font=ImageFont.truetype(FONT % "SemiBold", 136), fill=NAVY)
im.resize((256, 128), Image.LANCZOS).convert("RGBA").save("meta/banner.png")

n = 32000 * 2
with wave.open("meta/banner.wav", "wb") as w:
    w.setnchannels(2); w.setsampwidth(2); w.setframerate(32000)
    for i in range(n):
        t = i / 32000
        v = sum(a * math.sin(2*math.pi*hz*(t-s)) * math.exp(-3.2*(t-s)) for hz, s, a in ((659.3, 0, 1), (1318.5, 0, .25), (987.8, .22, .8), (1480, .5, .5)) if t >= s)
        w.writeframesraw(struct.pack("<hh", *[int(4300 * v * min(1, t*150, (2-t)*8))]*2))
