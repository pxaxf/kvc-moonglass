#!/usr/bin/env python3
"""Draws everything pictorial: data/bg.bin (the interface's backdrop), the icons of
3DS and Windows, the banner and its sound. Original artwork: a pale moon, glass and waves."""
import math, struct, wave
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

NAVY, ICE, WHITE = (31, 58, 86), (111, 182, 230), (255, 255, 255)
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

def tile(w, h):
    """Clear blue, lighter at the upper left, with one sheet of light across it."""
    yy, xx = np.mgrid[0:h, 0:w]
    t = np.clip((xx / w * .45 + yy / h * .75) / 1.2, 0, 1)[..., None]
    im = np.array([150, 206, 244.]) * (1 - t) + np.array([44, 112, 186.]) * t
    s = np.clip(1 - np.abs((xx + yy * .6) / h - .62) / .30, 0, 1)[..., None] ** 1.4 * .20
    return Image.fromarray(np.clip(im * (1 - s) + 255 * s, 0, 255).astype("uint8"))

def mark(im, cx, cy, r):
    """The logo: a glass crescent sending out waves."""
    S = 3
    W, H = im.width * S, im.height * S
    yy, xx = np.mgrid[0:H, 0:W] / S
    a = np.clip((r - np.hypot(xx - cx, yy - cy)) * S + .5, 0, 1)
    b = np.clip((r * .80 - np.hypot(xx - cx - r * .40, yy - cy)) * S + .5, 0, 1)
    cres = a * (1 - b)
    wx, wy = xx - cx - r * .10, yy - cy
    q, ang = np.hypot(wx, wy), np.abs(np.arctan2(wy, wx))
    waves = np.clip((r * .115 - q) * S + .5, 0, 1)
    for k in (.40, .70):
        end = np.hypot(wx - r * k * math.cos(.75), np.abs(wy) - r * k * math.sin(.75))      # round ends
        d = np.where(ang < .75, np.abs(q - r * k), end)
        waves = np.maximum(waves, np.clip((r * .0575 - d) * S + .5, 0, 1))
    down = lambda m: Image.fromarray((m * 255).astype("uint8")).resize(im.size, Image.LANCZOS)
    shade = down(np.maximum(cres, waves)).filter(ImageFilter.GaussianBlur(r * .10)).point(lambda v: v * 5 // 12)
    im.paste(Image.new("RGB", im.size, (18, 58, 108)), (0, int(r * .08)), shade)
    k = np.clip((yy - cy + r) / (2 * r), 0, 1)[..., None]                    # white above, ice below
    body = np.array([255, 255, 255.]) * (1 - k) + np.array([186, 222, 248.]) * k
    im.paste(Image.fromarray(body.astype("uint8")).resize(im.size, Image.LANCZOS), (0, 0), down(cres))
    im.paste(Image.new("RGB", im.size, WHITE), (0, 0), down(waves))
    return im

# the interface: the same sky, but calm, so that writing on it stays readable
sky = backdrop(320, 240, (262, 40), 62)
flat = np.linspace(0, 1, 240)[:, None, None]
flat = np.array([226, 239, 248.]) * (1 - flat) + np.array([158, 198, 228.]) * flat
bg = rgb565(sky * .45 + flat * .55)
bg.T[:, ::-1].astype("<u2").tofile("data/bg.bin")                    # columns first, bottom row first

K = 8
mark(tile(48*K, 48*K), 22*K, 24*K, 16.5*K).resize((48, 48), Image.LANCZOS).save("meta/icon.png")

# Windows: rounded corners, every size drawn on its own
big = mark(tile(1024, 1024), 470, 512, 350)
m = Image.new("L", (1024, 1024)); ImageDraw.Draw(m).rounded_rectangle([24, 24, 1000, 1000], 210, fill=255)
big.putalpha(m)
big.resize((256, 256), Image.LANCZOS).save("pc/mooncast.ico", sizes=[(n, n) for n in (16, 20, 24, 32, 40, 48, 64, 128, 256)])

im = Image.fromarray(backdrop(1024, 512, (822, 130), 176).astype("uint8"))
im = glass(im, (50, 112, 974, 400), 56)
m = Image.new("L", im.size); ImageDraw.Draw(m).rounded_rectangle([90, 152, 298, 360], 48, fill=255)
logo = im.copy(); logo.paste(mark(tile(208, 208), 96, 104, 72), (90, 152))
im = Image.composite(logo, im, m)
d = ImageDraw.Draw(im)
d.text((338, 146), "KvC", font=ImageFont.truetype(FONT % "SemiBold", 78), fill=(44, 116, 180))
d.text((336, 222), "Mooncast", font=ImageFont.truetype(FONT % "SemiBold", 134), fill=NAVY)
im.resize((256, 128), Image.LANCZOS).convert("RGBA").save("meta/banner.png")

n = 32000 * 2
with wave.open("meta/banner.wav", "wb") as w:
    w.setnchannels(2); w.setsampwidth(2); w.setframerate(32000)
    for i in range(n):
        t = i / 32000
        v = sum(a * math.sin(2*math.pi*hz*(t-s)) * math.exp(-3.2*(t-s)) for hz, s, a in ((659.3, 0, 1), (1318.5, 0, .25), (987.8, .22, .8), (1480, .5, .5)) if t >= s)
        w.writeframesraw(struct.pack("<hh", *[int(4300 * v * min(1, t*150, (2-t)*8))]*2))
