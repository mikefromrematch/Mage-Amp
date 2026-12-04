"""Paint the Orb, Attuner, Omen, Familiar and Hex symbols in the brush-ink style of the MAGE mark:
chunky strokes with clumped ends, dry-brush tails, drip streaks and splatter.

usage: python brush_symbols.py <repo root>     (needs numpy and Pillow)
writes assets/brand/orb_brush_light.png, attuner_brush_light.png, omen_brush_light.png, familiar_brush_light.png and hex_brush_light.png
(light ink on transparent, like spell_sigil_light.png), used by make_app_icons.py.
"""
import sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

S = 2000


class Ink:
    def __init__(self, seed):
        self.rng = np.random.default_rng(seed)
        self.img = Image.new('L', (S, S), 0)      # the body of the ink (softened, then re-cut)
        self.d = ImageDraw.Draw(self.img)
        self.fine = Image.new('L', (S, S), 0)     # hairs, spray and thin runs (kept sharp)
        self.f = ImageDraw.Draw(self.fine)

    def dot(self, p, r):
        self.d.ellipse([p[0] - r, p[1] - r, p[0] + r, p[1] + r], fill=255)

    def path(self, pts, step=3.0):
        pts = np.array(pts, float)
        out = []
        for a, b in zip(pts[:-1], pts[1:]):
            n = int(np.linalg.norm(b - a) / step) + 1
            for t in np.linspace(0, 1, n, endpoint=False):
                out.append(a + (b - a) * t)
        out.append(pts[-1])
        return np.array(out)

    def stroke(self, pts, w0, w1, jitter=5.0, wobble=0.16, ragged=True):
        """A loaded brush: stamped round tips with a wavering width and ragged edges."""
        seg = self.path(pts)
        n = len(seg)
        phase = self.rng.uniform(0, 6)
        for i, p in enumerate(seg):
            t = i / max(1, n - 1)
            w = (w0 + (w1 - w0) * t) * (1 + wobble * np.sin(i * 0.045 + phase) + self.rng.normal(0, 0.04))
            q = p + self.rng.normal(0, jitter, 2)
            self.dot(q, w)
            if ragged and self.rng.random() < 0.35:   # bristle nicks along the edge
                a = self.rng.uniform(0, 2 * np.pi)
                e = q + np.array([np.cos(a), np.sin(a)]) * w * self.rng.uniform(0.9, 1.12)
                self.dot(e, w * self.rng.uniform(0.06, 0.16))
        # Streaky hairlines along the stroke, like the dry edges on the mark.
        for _ in range(int(len(seg) / 40)):
            i0 = self.rng.integers(0, max(1, n - 30))
            i1 = min(n - 1, i0 + self.rng.integers(15, 60))
            side = self.rng.choice([-1, 1]) * (w0 + w1) * 0.5 * self.rng.uniform(0.95, 1.2)
            d = seg[min(n - 1, i0 + 1)] - seg[i0]
            d /= np.linalg.norm(d) + 1e-9
            nv = np.array([-d[1], d[0]]) * side
            self.f.line([tuple(seg[i0] + nv), tuple(seg[i1] + nv)], fill=255, width=int(self.rng.uniform(2, 5)))
        return seg

    def clump(self, c, r, n=12):
        """Pooled ink where the brush landed: a lumpy knot of blobs."""
        c = np.array(c, float)
        for _ in range(n):
            q = c + self.rng.normal(0, r * 0.38, 2)
            self.dot(q, r * self.rng.uniform(0.35, 0.75))
        for _ in range(n // 2):   # little beads on the rim
            a = self.rng.uniform(0, 2 * np.pi)
            q = c + np.array([np.cos(a), np.sin(a)]) * r * self.rng.uniform(0.8, 1.15)
            self.dot(q, r * self.rng.uniform(0.12, 0.25))

    def dry_tail(self, end, direction, width, length, hairs=18, spread=0.10):
        """Bristles dragging off the end of a stroke."""
        dv = np.array(direction, float)
        dv /= np.linalg.norm(dv) + 1e-9
        nv = np.array([-dv[1], dv[0]])
        for _ in range(hairs):
            off = self.rng.uniform(-1, 1) * width
            L = length * self.rng.uniform(0.35, 1.0)
            ang = self.rng.normal(0, spread)
            d2 = np.array([dv[0] * np.cos(ang) - dv[1] * np.sin(ang), dv[0] * np.sin(ang) + dv[1] * np.cos(ang)])
            a = np.array(end) + nv * off
            pts = [a + d2 * L * k / 8 + nv * self.rng.normal(0, 1.5) for k in range(9)]
            w0 = self.rng.uniform(2.0, 7.0)
            for k in range(8):   # taper each hair
                wk = max(1, int(round(w0 * (1 - k / 9))))
                self.f.line([tuple(pts[k]), tuple(pts[k + 1])], fill=255, width=wk)

    def drips(self, x0, x1, y, count, longest=420):
        """Ink running down from a stroke: clusters of thin tapering streaks."""
        for _ in range(count):
            x = self.rng.uniform(x0, x1)
            L = longest * self.rng.uniform(0.25, 1.0) ** 1.4
            w = self.rng.uniform(5, 17)
            lean = self.rng.normal(0, 4)
            self.d.polygon([(x - w, y), (x + w, y), (x + lean + w * 0.25, y + L), (x + lean - w * 0.25, y + L)], fill=255)
            if self.rng.random() < 0.35:
                self.dot((x + lean, y + L), w * 0.45)
            for _ in range(self.rng.integers(1, 4)):   # hair-thin runs beside it
                hx = x + self.rng.normal(0, w * 1.6)
                hl = L * self.rng.uniform(0.3, 1.1)
                self.f.line([(hx, y), (hx + lean * 0.5, y + hl)], fill=255, width=int(self.rng.uniform(2, 5)))

    def splatter(self, centre, rx, ry, count, near=None):
        c = np.array(centre, float)
        for _ in range(count):
            if near is not None and self.rng.random() < 0.6:
                p = near[self.rng.integers(len(near))] + self.rng.normal(0, 70, 2)
            else:
                a = self.rng.uniform(0, 2 * np.pi)
                k = self.rng.uniform(0.35, 1.0)
                p = c + np.array([np.cos(a) * rx, np.sin(a) * ry]) * k
            r = self.rng.pareto(2.0) * 2.2 + 1.2
            if r < 30:
                draw = self.f if r < 7 else self.d
                if self.rng.random() < 0.25:   # flicked drops
                    a = self.rng.uniform(0, np.pi)
                    q = p + np.array([np.cos(a), np.sin(a)]) * r * 2.5
                    draw.line([tuple(p), tuple(q)], fill=255, width=max(1, int(r)))
                draw.ellipse([p[0] - r, p[1] - r, p[0] + r, p[1] + r], fill=255)

    def finish(self, out_path):
        # Organic edges: soften, add paper grain, threshold back to crisp ink.
        a = np.array(self.img.filter(ImageFilter.GaussianBlur(3.0))).astype(float)
        grain = np.zeros((S, S))
        for div, amt in ((8, 0.22), (3, 0.16)):   # coarse lumps and fine paper tooth
            g = (self.rng.random((S // div, S // div)) * 255).astype(np.uint8)
            grain += (np.array(Image.fromarray(g).resize((S, S), Image.BICUBIC)).astype(float) - 128) * amt
        a = np.clip((a + grain - 112) * 7, 0, 255)
        fine = np.array(self.fine.filter(ImageFilter.GaussianBlur(0.7))).astype(float)
        a = np.maximum(a, np.clip(fine * 1.4, 0, 255)).astype(np.uint8)
        ys, xs = np.where(a > 20)
        pad = 30
        box = (xs.min() - pad, ys.min() - pad, xs.max() + pad, ys.max() + pad)
        rgba = np.zeros((S, S, 4), np.uint8)
        rgba[..., :3] = (237, 244, 255)
        rgba[..., 3] = a
        out = Image.fromarray(rgba).crop(box)
        out.thumbnail((1000, 1000))
        out.save(out_path, optimize=True)
        return out


def orb(path):
    """A brushed ring with an EQ curve slashed through it."""
    k = Ink(7)
    cx, cy, R = 1000, 900, 470
    # The ring: one loaded stroke round from the top right, overlapping where it started.
    th = np.linspace(np.radians(-70), np.radians(300), 220)
    ring = [(cx + R * np.cos(t) * (1 + 0.025 * np.sin(3 * t)), cy + R * np.sin(t)) for t in th]
    seg = k.stroke(ring, 70, 52, jitter=4)
    k.clump(seg[0], 92)
    k.dry_tail(seg[-1], seg[-1] - seg[-12], 46, 150, hairs=16, spread=0.08)
    # A thinner second pass, like the scratchy outer hairs on the mark's ring.
    th2 = np.linspace(np.radians(-40), np.radians(120), 90)
    for off in (68, 80):
        hair = k.path([(cx + (R + off) * np.cos(t), cy + (R + off - 6) * np.sin(t)) for t in th2])
        k.f.line([tuple(p) for p in hair], fill=255, width=4 if off == 68 else 2)

    # The EQ curve: a hard horizontal slash with a bump and a scoop, fraying at both ends.
    xs = np.linspace(330, 1700, 60)
    curve = [(x, cy + 95 - 95 * np.exp(-((x - 820) / 140) ** 2) + 110 * np.exp(-((x - 1210) / 150) ** 2)) for x in xs]
    seg = k.stroke(curve, 30, 42, jitter=3, wobble=0.22)
    k.dry_tail(seg[0], seg[0] - seg[10], 34, 420, hairs=34, spread=0.05)
    k.dry_tail(seg[-1], seg[-1] - seg[-10], 40, 260, hairs=22, spread=0.07)
    k.clump(seg[-6], 44)

    # The drop inside, echoing the mark.
    k.clump((cx - 90, cy - 190), 46, n=8)
    k.d.polygon([(cx - 104, cy - 170), (cx - 76, cy - 170), (cx - 88, cy - 60)], fill=255)

    # Ink running off the bottom of the ring and the slash.
    k.drips(cx - 280, cx - 120, cy + R - 60, 6, 380)
    k.drips(cx + 150, cx + 300, cy + R - 70, 5, 330)
    k.drips(560, 700, cy + 120, 4, 260)
    k.splatter((cx, cy), 780, 660, 1300, near=np.array(ring))
    return k.finish(path)


def attuner(path):
    """A brushed tuning fork, ringing."""
    k = Ink(23)
    cx = 1000
    top, base, foot = 430, 1080, 1560
    # Prongs: like the mark's uprights, clumped at the top.
    left = k.stroke([(cx - 230, top), (cx - 236, base - 120)], 72, 64, jitter=4)
    right = k.stroke([(cx + 230, top + 20), (cx + 226, base - 120)], 70, 66, jitter=4)
    k.clump(left[0], 96)
    k.clump(right[0], 90)
    # The U joining them.
    th = np.linspace(np.radians(180), np.radians(0), 80)
    k.stroke([(cx + 232 * np.cos(t), base - 120 + 200 * np.sin(t)) for t in th], 66, 66, jitter=3)
    # The stem, dragged down and running.
    stem = k.stroke([(cx, base + 60), (cx + 6, foot)], 50, 30, jitter=4)
    k.dry_tail(stem[-1], (0.05, 1), 30, 160, hairs=14, spread=0.04)
    # The ring: vibration arcs either side, thinner and quicker.
    for side in (-1, 1):
        for i, (r, w) in enumerate(((470, 26), (610, 18))):
            th = np.linspace(np.radians(-38), np.radians(38), 50)
            pts = [(cx + side * r * np.cos(t), 700 + r * np.sin(t)) for t in th]
            seg = k.stroke(pts, w, w * 0.6, jitter=2.5, wobble=0.3)
            k.dry_tail(seg[-1], seg[-1] - seg[-6], w, 110 + 50 * i, hairs=12, spread=0.1)
            k.dry_tail(seg[0], seg[0] - seg[5], w * 0.8, 60 + 30 * i, hairs=8, spread=0.12)
    # Drips under the prongs and the U.
    k.drips(cx - 290, cx - 180, base - 20, 7, 420)
    k.drips(cx + 170, cx + 290, base - 30, 6, 380)
    k.splatter((cx, 950), 800, 760, 1300, near=np.concatenate([left, right, stem]))
    return k.finish(path)


def omen(path):
    """A slit-pupilled eye, weeping ink, with three strokes of warning above it."""
    k = Ink(41)
    cx, cy, W = 1000, 960, 660
    t = np.linspace(-1, 1, 120)
    # The lids: two loaded strokes crossing at the corners and dragging off the ends.
    upper = [(cx + W * x, cy + 30 - 330 * (1 - x * x) ** 0.85 + 26 * x) for x in t]
    lower = [(cx - W * x * 0.96, cy + 20 + 270 * (1 - x * x) ** 0.9 + 26 * -x) for x in t]
    up = k.stroke(upper, 46, 62, jitter=4)
    lo = k.stroke(lower, 50, 30, jitter=4)
    k.clump(up[0], 66)
    k.dry_tail(up[-1], (1, 0.28), 50, 300, hairs=30, spread=0.07)
    k.dry_tail(lo[-1], (-1, -0.12), 34, 260, hairs=24, spread=0.07)
    # The iris: a broken ring, then the slit.
    th = np.linspace(np.radians(-60), np.radians(262), 130)
    iris = k.stroke([(cx + 188 * np.cos(a), cy - 8 + 196 * np.sin(a)) for a in th], 30, 22, jitter=3)
    k.dry_tail(iris[-1], iris[-1] - iris[-8], 20, 70, hairs=10)
    k.stroke([(cx + 4, cy - 150), (cx, cy - 10)], 10, 46, jitter=2, wobble=0.08)
    k.stroke([(cx, cy - 10), (cx - 4, cy + 150)], 46, 8, jitter=2, wobble=0.08)
    # Three strokes above, the middle one longest.
    marks = []
    for x0, y0, x1, y1, w in ((cx - 400, 470, cx - 310, 640, 34), (cx + 6, 250, cx + 2, 530, 44), (cx + 410, 480, cx + 318, 650, 34)):
        seg = k.stroke([(x0, y0), (x1, y1)], w, w * 0.45, jitter=3)
        k.clump(seg[0], w * 1.35, n=9)
        k.dry_tail(seg[-1], seg[-1] - seg[-6], w * 0.45, 70, hairs=8, spread=0.06)
        marks.append(seg)
    # It weeps.
    k.drips(cx - 330, cx - 190, cy + 230, 6, 420)
    k.drips(cx - 60, cx + 70, cy + 270, 7, 560)
    k.drips(cx + 210, cx + 330, cy + 220, 5, 360)
    k.splatter((cx, cy), 820, 700, 1250, near=np.concatenate([up, lo] + marks))
    return k.finish(path)


def curve(pts, n=20):
    """A smooth line through some points (Catmull-Rom)."""
    p = np.array(pts, float)
    p = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]])
    out = []
    for i in range(1, len(p) - 2):
        a, b, c, d = p[i - 1:i + 3]
        for t in np.linspace(0, 1, n, endpoint=False):
            out.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    out.append(p[-2])
    return out


def familiar(path, pupils=True):
    """A cat's face in a few strokes. The plugin's window uses it without pupils and draws its own."""
    k = Ink(29)
    cx = 1000
    strokes = []
    for m in (-1, 1):       # ears and brow
        pts = curve([(cx + m * 70, 640), (cx + m * 230, 610), (cx + m * 330, 560)]) + [(cx + m * 520, 300)]
        strokes.append(k.stroke(pts, 40, 54, jitter=4))
    for m, end in ((-1, 36), (1, 30)):      # cheeks, meeting at the chin
        pts = curve([(cx + m * 525, 300), (cx + m * 600, 620), (cx + m * 590, 900), (cx + m * 430, 1170), (cx + m * 190, 1320), (cx + m * 15, 1361)])
        strokes.append(k.stroke(pts, 56, end, jitter=4))
    k.clump((cx - 522, 300), 66)
    k.clump((cx + 522, 300), 62)
    for m in (-1, 1):
        x, y = cx + m * 270, 850
        lid = k.stroke(curve([(x - m * 180, y + 75), (x - m * 40, y - 75), (x + m * 185, y - 120)]), 20, 36, jitter=3)
        k.stroke(curve([(x - m * 180, y + 75), (x + m * 20, y + 90), (x + m * 185, y - 120)]), 24, 20, jitter=3)
        k.dry_tail(lid[-1], lid[-1] - lid[-10], 30, 110, hairs=12, spread=.08)
        for a in (-.16, .03, .22):      # whiskers
            p = (cx + m * 215, 1085 + a * 250)
            k.dot(p, 13)
            w = curve([p, (p[0] + m * 230, p[1] + a * 230 - 14), (p[0] + m * 560, p[1] + a * 560 + 26)])
            k.stroke(w, 9, 3, jitter=1.2, ragged=False)
            k.dry_tail(w[-1], (m, a + .07), 4, 130, hairs=5, spread=.05)
        k.stroke(curve([(cx + m * 4, 1150), (cx + m * 50, 1205), (cx + m * 125, 1222)]), 17, 7, jitter=2)
    k.d.polygon([(cx - 66, 1070), (cx + 66, 1070), (cx, 1150)], fill=255)
    k.clump((cx, 1095), 36, n=7)
    k.stroke([(cx, 1130), (cx, 1180)], 16, 14, jitter=2)
    k.drips(cx - 420, cx - 280, 1170, 6, 380)
    k.drips(cx - 60, cx + 60, 1370, 7, 440)
    k.drips(cx + 260, cx + 400, 1180, 5, 330)
    k.splatter((cx, 880), 860, 760, 1250, near=np.concatenate(strokes))
    # Wipe the eyes clean of splatter, so the pupils stand out.
    for m in (-1, 1):
        x, y = cx + m * 276, 850
        inside = [tuple(p) for p in curve([(x - m * 125, y + 48), (x - m * 30, y - 38), (x + m * 105, y - 72), (x + m * 20, y + 60), (x - m * 125, y + 48)])]
        for d in (k.d, k.f):
            d.polygon(inside, fill=0)
        if pupils:
            k.d.polygon([(x, y - 80), (x + 27, y + 4), (x, y + 86), (x - 27, y + 4)], fill=255)
    return k.finish(path)


def hexagon(k, cx, cy, R, w):
    """Each side is its own stroke and runs a little past the corner."""
    v = [(cx + R * np.sin(a), cy - R * np.cos(a)) for a in np.radians(np.arange(0, 361, 60))]
    strokes = []
    for i in range(6):
        p, q = np.array(v[i]), np.array(v[i + 1])
        d = (q - p) / np.linalg.norm(q - p)
        middle = (p + q) / 2 + k.rng.normal(0, 7, 2)
        s = k.stroke([p - d * 10, middle, q + d * 22], w * 1.12, w * 0.86, jitter=3.5, wobble=.1)
        strokes.append(s)
        if i in (0, 2, 5):
            k.dry_tail(s[-1], d, w * .7, 120 if i else 170, hairs=14, spread=.07)
    return v, np.concatenate(strokes)


def hex_sigil(path):
    """A hexagon with four uneven steps scratched into it."""
    k = Ink(66)
    cx, cy, R = 1000, 860, 640
    v, near = hexagon(k, cx, cy, R, 56)
    k.clump(v[0], 76)
    k.clump(v[4], 66)
    for x, top, bottom, w in ((-250, -40, 250, 40), (-85, -270, 290, 46), (85, -110, 270, 40), (250, 30, 235, 36)):
        s = k.stroke([(cx + x + 14, cy + top), (cx + x - 4, cy + (top + bottom) / 2), (cx + x, cy + bottom)], w, w * .75, jitter=3.5)
        k.dry_tail(s[0], s[0] - s[9], w * .7, 90, hairs=12, spread=.07)
    k.drips(cx - 110, cx - 60, cy + 270, 3, 300)
    k.drips(cx - 400, cx - 230, cy + 420, 6, 420)
    k.drips(cx + 180, cx + 400, cy + 420, 6, 400)
    k.drips(cx - 30, cx + 40, cy + 640, 4, 300)
    k.splatter((cx, cy), 880, 820, 1250, near=near)
    return k.finish(path)


def hex_frame(path):
    """An empty hexagon. The plugin's window draws its rings inside, so it has to know where the hexagon is
    in the picture: centre (0.48704, 0.47518) and corner radius 0.38610 of the width (HexEditor.h)."""
    k = Ink(31)
    cx, cy, R = 1000, 860, 700
    _, near = hexagon(k, cx, cy, R, 30)
    k.clump((cx, cy - R), 46)
    k.clump((cx - R * np.sin(np.radians(60)), cy + R / 2), 38)
    k.drips(cx - 480, cx - 200, cy + 470, 8, 380)
    k.drips(cx + 200, cx + 500, cy + 450, 8, 380)
    k.drips(cx - 30, cx + 30, cy + 700, 4, 260)
    k.splatter((cx, cy), 900, 840, 700, near=near)
    inside = [(cx + R * .93 * np.sin(a), cy - R * .93 * np.cos(a)) for a in np.radians(np.arange(0, 360, 60))]
    for d in (k.d, k.f):
        d.polygon(inside, fill=0)
    return k.finish(path)


def in_app_logo(light_png, out_dir, name, size=460):
    """The pair the plugins draw with (see drawLogo): white ink with alpha, which the
    UI tints with the theme gradient, and a soft glow of the same size."""
    im = Image.open(light_png).convert('RGBA')
    im.thumbnail((size, size), Image.LANCZOS)
    alpha = im.getchannel('A')
    white = Image.new('RGBA', im.size, (255, 255, 255, 0))
    ink = white.copy()
    ink.putalpha(alpha)
    ink.save(out_dir / f'{name}_ink.png', optimize=True)
    pad = int(size * 0.06)   # room for the glow to spread
    big = Image.new('L', (im.width + 2 * pad, im.height + 2 * pad), 0)
    big.paste(alpha, (pad, pad))
    soft = big.filter(ImageFilter.GaussianBlur(size * 0.022)).point(lambda v: min(255, int(v * 1.8)))
    soft = soft.crop((pad, pad, pad + im.width, pad + im.height))
    glow = white.copy()
    glow.putalpha(soft)
    glow.save(out_dir / f'{name}_glow.png', optimize=True)


if __name__ == '__main__':
    root = Path(sys.argv[1])
    out = root / 'assets' / 'brand'
    orb(out / 'orb_brush_light.png')
    attuner(out / 'attuner_brush_light.png')
    omen(out / 'omen_brush_light.png')
    in_app_logo(out / 'orb_brush_light.png', root / 'assets', 'orb_sigil')
    in_app_logo(out / 'attuner_brush_light.png', root / 'assets', 'attuner_sigil')
    in_app_logo(out / 'omen_brush_light.png', root / 'assets', 'omen_sigil')
    familiar(out / 'familiar_brush_light.png')
    in_app_logo(out / 'familiar_brush_light.png', root / 'assets', 'familiar_sigil')
    familiar(out / 'familiar_blank_light.png', pupils=False)
    in_app_logo(out / 'familiar_blank_light.png', root / 'assets', 'familiar_face', size=900)
    hex_sigil(out / 'hex_brush_light.png')
    in_app_logo(out / 'hex_brush_light.png', root / 'assets', 'hex_sigil')
    hex_frame(out / 'hex_frame_light.png')
    in_app_logo(out / 'hex_frame_light.png', root / 'assets', 'hex_frame', size=900)
    print('ok')
