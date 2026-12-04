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
# MAGE Orb, MAGE Attuner, MAGE Omen, MAGE Familiar and MAGE Hex: brush-ink symbols in the mark's style, painted by
# brush_symbols.py (run that first if you change them).
icon(root / 'assets' / 'brand' / 'orb_brush_light.png', True,
     ['#59ddff', '#b06bff', '#ff70d5'], True, 640, 560, 10, glow=(176, 107, 255)).save(out / 'orb_icon.png')
icon(root / 'assets' / 'brand' / 'attuner_brush_light.png', True,
     ['#59ddff', '#458bff', '#b06bff'], True, 600, 620, 10).save(out / 'attuner_icon.png')
icon(root / 'assets' / 'brand' / 'omen_brush_light.png', True,
     ['#59ddff', '#b06bff', '#ff70d5'], True, 660, 600, 6, glow=(255, 112, 213)).save(out / 'omen_icon.png')
icon(root / 'assets' / 'brand' / 'familiar_brush_light.png', True,
     ['#59ddff', '#b06bff', '#ff70d5'], True, 640, 620, 14, glow=(255, 112, 213)).save(out / 'familiar_icon.png')
icon(root / 'assets' / 'brand' / 'hex_brush_light.png', True,
     ['#59ddff', '#b06bff', '#ff70d5'], True, 640, 620, 14, glow=(176, 107, 255)).save(out / 'hex_icon.png')
print('ok')
