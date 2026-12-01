"""Draw MAGE suite app icons on the same tile as the Attuner icon.

usage: python make_icons.py <repo root>
"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFilter, ImageChops

root = Path(sys.argv[1])
S = 1024
TILE = (102, 92, 922, 914)   # measured from attuner_icon.png
RADIUS = 186
EDGE = (64, 83, 106, 255)


def hex2rgb(h):
    h = h.lstrip('#')
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def lerp(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


def tile():
    """Dark rounded tile: vertical navy gradient, soft violet bloom, steel edge."""
    bg = Image.new('RGBA', (S, S))
    top, bottom = (49, 55, 80), (15, 20, 32)
    px = bg.load()
    for y in range(S):
        c = lerp(top, bottom, max(0.0, min(1.0, (y - TILE[1]) / (TILE[3] - TILE[1]))))
        for x in range(S):
            px[x, y] = c + (255,)
    bloom = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(bloom).ellipse((262, 300, 762, 760), fill=(70, 50, 110, 90))
    bloom = bloom.filter(ImageFilter.GaussianBlur(120))
    bg = Image.alpha_composite(bg, bloom)

    mask = Image.new('L', (S, S), 0)
    ImageDraw.Draw(mask).rounded_rectangle(TILE, RADIUS, fill=255)
    out = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    out.paste(bg, (0, 0), mask)
    ImageDraw.Draw(out).rounded_rectangle(TILE, RADIUS, outline=EDGE, width=4)
    return out


def ink_mask(path, light_on_transparent):
    """Alpha mask of the artwork, cropped to its ink."""
    im = Image.open(path).convert('RGBA')
    a = im.getchannel('A')
    if not light_on_transparent:
        # Black ink on white: ink strength is darkness times opacity.
        dark = ImageChops.invert(im.convert('L'))
        a = ImageChops.multiply(a, dark)
    box = a.point(lambda v: 255 if v > 24 else 0).getbbox()
    return a.crop(box)


def gradient(size, stops, diagonal):
    w, h = size
    g = Image.new('RGB', size)
    px = g.load()
    cols = [hex2rgb(c) for c in stops]
    n = len(cols) - 1
    for y in range(h):
        for x in range(w):
            t = (x / w + y / h) * 0.5 if diagonal else x / w
            t = max(0.0, min(1.0, t))
            i = min(n - 1, int(t * n))
            px[x, y] = lerp(cols[i], cols[i + 1], t * n - i)
    return g


def icon(art, light, stops, diagonal, box_w, box_h, y_shift=0, glow=(89, 221, 255)):
    base = tile()
    m = ink_mask(art, light)
    scale = min(box_w / m.width, box_h / m.height)
    m = m.resize((int(m.width * scale), int(m.height * scale)), Image.LANCZOS)
    x = (S - m.width) // 2
    y = (TILE[1] + TILE[3]) // 2 - m.height // 2 + y_shift
    full = Image.new('L', (S, S), 0)
    full.paste(m, (x, y))

    halo = Image.new('RGBA', (S, S), glow + (0,))
    halo.putalpha(full.filter(ImageFilter.GaussianBlur(18)).point(lambda v: int(v * 0.55)))
    base = Image.alpha_composite(base, halo)

    fill = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    fill.paste(gradient(m.size, stops, diagonal), (x, y))
    fill.putalpha(full)
    return Image.alpha_composite(base, fill)


out = root / 'assets' / 'brand'
# MAGE amp: the brush wordmark from the amp header, in the Arcane cyan -> violet -> pink ink.
icon(root / 'assets' / 'brand' / 'mage_wordmark_original.png', False,
     ['#59ddff', '#458bff', '#b06bff', '#ff70d5'], True, 640, 600, 10).save(out / 'mage_icon.png')
# MAGE Spell: the Spell sigil, in violet -> pink with a violet glow.
icon(root / 'assets' / 'brand' / 'spell_sigil_light.png', True,
     ['#59ddff', '#b06bff', '#ff70d5'], True, 600, 560, 10, glow=(176, 107, 255)).save(out / 'spell_icon.png')
# MAGE Orb: the Orb itself, a glowing sphere with latitude lines (lows to highs).
def orb_icon():
    base = tile()
    cx, cy, r = S // 2, (TILE[1] + TILE[3]) // 2, 270
    halo = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(halo).ellipse((cx - r - 40, cy - r - 40, cx + r + 40, cy + r + 40), fill=(176, 107, 255, 150))
    base = Image.alpha_composite(base, halo.filter(ImageFilter.GaussianBlur(50)))

    body = Image.new('RGB', (S, S))
    stops = [hex2rgb(c) for c in ('#59ddff', '#ff70d5', '#b06bff')]
    px = body.load()
    for y in range(cy - r, cy + r + 1):
        t = (y - (cy - r)) / (2 * r)
        c = lerp(stops[0], stops[1], t / 0.55) if t < 0.55 else lerp(stops[1], stops[2], (t - 0.55) / 0.45)
        for x in range(cx - r, cx + r + 1):
            d = ((x - cx) ** 2 + (y - cy) ** 2) ** 0.5 / r
            shade = 1.0 - 0.55 * max(0.0, d - 0.35) / 0.65
            px[x, y] = tuple(int(v * shade) for v in c)
    mask = Image.new('L', (S, S), 0)
    ImageDraw.Draw(mask).ellipse((cx - r, cy - r, cx + r, cy + r), fill=255)
    sphere = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    sphere.paste(body, (0, 0), mask)

    lines = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(lines)
    for k in range(1, 7):
        import math
        a = math.pi * k / 7
        y = cy - r * math.cos(a)
        hw = r * math.sin(a)
        d.ellipse((cx - hw, y - hw * 0.14, cx + hw, y + hw * 0.14), outline=(237, 244, 255, 70), width=3)
    for w in (0.35, 0.7):
        d.ellipse((cx - r * w, cy - r, cx + r * w, cy + r), outline=(237, 244, 255, 45), width=3)
    lines.putalpha(ImageChops.multiply(lines.getchannel('A'), mask))
    sphere = Image.alpha_composite(sphere, lines)

    shine = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(shine).ellipse((cx - 150, cy - 190, cx - 10, cy - 100), fill=(255, 255, 255, 120))
    shine = shine.filter(ImageFilter.GaussianBlur(22))
    shine.putalpha(ImageChops.multiply(shine.getchannel('A'), mask))
    sphere = Image.alpha_composite(sphere, shine)

    out_img = Image.alpha_composite(base, sphere)
    ImageDraw.Draw(out_img).ellipse((cx - r, cy - r, cx + r, cy + r), outline=(237, 244, 255, 150), width=4)
    return out_img


orb_icon().save(out / 'orb_icon.png')
print('ok')
