#!/usr/bin/env python3
"""uwp_assets.py - make the tile / splash images of the Xbox (UWP) apps.
If platform/uwp/art/<game>.png exists (square artwork on a black background), it is scaled
into every image; otherwise the images are drawn with the program's own 8x8 font (src/app/font.h).
    python3 tools/uwp_assets.py      -> platform/uwp/assets/<game>/*.png   (needs Pillow)"""
import os, re
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
src = open(os.path.join(ROOT, 'src/app/font.h')).read()
rows = re.findall(r'\{((?:0x[0-9A-Fa-f]{2},?){8})\}', src)
FONT = [[int(v, 16) for v in r.split(',') if v] for r in rows]

GAMES = {
    # id: (line 1, line 2, small icon text, background top, background bottom, accent)
    'nbajam':   ('NBA JAM', '1993', 'JAM',  (26, 10, 60), (70, 20, 110), (255, 128, 32)),
    'nbajamte': ('NBA JAM', 'T.E.', 'T.E.', (60, 10, 10), (120, 30, 20), (255, 200, 40)),
}
SIZES = {
    'StoreLogo.png': (50, 50), 'Square44x44Logo.png': (44, 44), 'Square150x150Logo.png': (150, 150),
    'Wide310x150Logo.png': (310, 150), 'SplashScreen.png': (620, 300),
}

def text(img, x, y, s, scale, col):
    px = img.load()
    for n, ch in enumerate(s):
        g = FONT[ord(ch) & 127]
        for r in range(8):
            for c in range(8):
                if g[r] >> c & 1:
                    for dy in range(scale):
                        for dx in range(scale):
                            X, Y = x + (n * 8 + c) * scale + dx, y + r * scale + dy
                            if 0 <= X < img.width and 0 <= Y < img.height: px[X, Y] = col

def draw(size, l1, l2, tiny, top, bot, acc):
    w, h = size
    if h < 60: l2 = tiny
    img = Image.new('RGBA', size)
    for y in range(h):
        t = y / max(1, h - 1)
        c = tuple(int(top[i] + (bot[i] - top[i]) * t) for i in range(3)) + (255,)
        for x in range(w): img.putpixel((x, y), c)
    small = h < 60
    lines = [l2] if small else [l1, l2]
    s1 = max(1, min((w - 4) // (8 * len(lines[0])), (h // 2 if not small else h - 4) // 8))
    if not small: s1 = max(1, min(s1, (w * 9 // 10) // (8 * len(l1))))
    s2 = s1 if small else max(1, min((w * 8 // 10) // (8 * len(l2)), s1))
    if small:
        tw = len(l2) * 8 * s1
        text(img, (w - tw) // 2 + s1, (h - 8 * s1) // 2 + s1, l2, s1, (0, 0, 0, 255))
        text(img, (w - tw) // 2, (h - 8 * s1) // 2, l2, s1, acc + (255,))
        return img
    total = 8 * s1 + 8 * s2 + 8 * s1 // 2
    y = (h - total) // 2
    for s, sc, col in ((l1, s1, acc), (l2, s2, (255, 255, 255))):
        tw = len(s) * 8 * sc
        text(img, (w - tw) // 2 + max(1, sc // 3), y + max(1, sc // 3), s, sc, (0, 0, 0, 255))
        text(img, (w - tw) // 2, y, s, sc, col + (255,))
        y += 8 * sc + 8 * s1 // 2
    return img

def from_art(art, size):
    # the square artwork, as large as fits, centred on black
    w, h = size
    side = min(w, h)
    img = Image.new('RGBA', size, (0, 0, 0, 255))
    img.paste(art.resize((side, side), Image.LANCZOS), ((w - side) // 2, (h - side) // 2))
    return img

for gid, (l1, l2, tiny, top, bot, acc) in GAMES.items():
    out = os.path.join(ROOT, 'platform/uwp/assets', gid)
    os.makedirs(out, exist_ok=True)
    art_path = os.path.join(ROOT, 'platform/uwp/art', gid + '.png')
    art = Image.open(art_path).convert('RGBA') if os.path.exists(art_path) else None
    for name, size in SIZES.items():
        img = from_art(art, size) if art else draw(size, l1, l2, tiny, top, bot, acc)
        img.save(os.path.join(out, name), optimize=True)
    print(out, '(artwork)' if art else '(font)')
