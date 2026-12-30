#!/usr/bin/env python3
"""The Shire asset baker: paints every texture the game uses, offline, from code.
Output: assets/shire.pak (zlib) + src/by_layers.h + assets/preview_*.png contact sheets.
Each layer: albedo RGBA (A = roughness, or alpha for cutout cards) and
            detail RGBA (RG = tangent-space normal xy, B = AO, A = height)."""
import numpy as np, zlib, struct, os, sys
from PIL import Image
S = 512
rng = np.random.default_rng(20261212)
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

yy, xx = np.mgrid[0:S, 0:S].astype(np.float32) / S   # 0..1

def spec_noise(f0, f1=None, seed=None, aniso=(1.0, 1.0)):
    """tileable band-limited noise, frequencies f0..f1 cycles per tile, normalised 0..1"""
    r = np.random.default_rng(seed) if seed is not None else rng
    f1 = f1 or f0 * 2
    w = r.standard_normal((S, S)).astype(np.float32)
    F = np.fft.fft2(w)
    fy = np.fft.fftfreq(S)[:, None] * S * aniso[1]
    fx = np.fft.fftfreq(S)[None, :] * S * aniso[0]
    fr = np.sqrt(fx * fx + fy * fy) + 1e-6
    m = (fr >= f0) & (fr <= f1)
    amp = np.where(m, 1.0 / fr, 0)
    n = np.real(np.fft.ifft2(F * amp)).astype(np.float32)
    n -= n.min(); n /= n.max() + 1e-9
    return n

def fbm(f=4, oct=5, seed=None, aniso=(1.0, 1.0)):
    r = np.random.default_rng(seed) if seed is not None else rng
    w = r.standard_normal((S, S)).astype(np.float32)
    F = np.fft.fft2(w)
    fy = np.fft.fftfreq(S)[:, None] * S * aniso[1]
    fx = np.fft.fftfreq(S)[None, :] * S * aniso[0]
    fr = np.sqrt(fx * fx + fy * fy) + 1e-6
    amp = np.where((fr >= f) & (fr <= f * 2 ** oct), fr ** -1.0, 0)
    n = np.real(np.fft.ifft2(F * amp)).astype(np.float32)
    n -= n.min(); n /= n.max() + 1e-9
    return n

def worley(cells, seed=0, jitter=0.9):
    """tileable cellular noise: returns F1, F2 distances (cell units) and cell id"""
    r = np.random.default_rng(seed)
    pts = r.random((cells, cells, 2)) * jitter + (1 - jitter) / 2
    ids = r.random((cells, cells))
    px = xx * cells; py = yy * cells
    cx = np.floor(px).astype(int); cy = np.floor(py).astype(int)
    F1 = np.full((S, S), 9.0, np.float32); F2 = np.full((S, S), 9.0, np.float32); ID = np.zeros((S, S), np.float32)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            nx = cx + dx; ny = cy + dy
            p = pts[ny % cells, nx % cells]
            d = np.sqrt((nx + p[..., 0] - px) ** 2 + (ny + p[..., 1] - py) ** 2)
            i = ids[ny % cells, nx % cells]
            closer = d < F1
            F2 = np.where(closer, F1, np.minimum(F2, d))
            ID = np.where(closer, i, ID)
            F1 = np.where(closer, d, F1)
    return F1, F2, ID

def blur(a, r=1):
    for _ in range(r):
        a = (a + np.roll(a, 1, 0) + np.roll(a, -1, 0) + np.roll(a, 1, 1) + np.roll(a, -1, 1)) / 5
    return a

def normal_from_height(h, strength):
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * strength
    gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5 * strength
    n = np.stack([-gx, gy, np.ones_like(h)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return n

def ao_from_height(h, k=3.0):
    b = blur(h, 6)
    return np.clip(1 - (b - h) * k, 0.35, 1)

def pack(alb, rough_or_alpha, h, nstr=6.0, ao=None, normal=None):
    if normal is None: normal = normal_from_height(h, nstr * S / 64)
    if ao is None: ao = ao_from_height(h)
    alb = np.broadcast_to(alb, (S, S, 3)); ra = np.broadcast_to(np.asarray(rough_or_alpha, np.float32), (S, S))
    A = np.concatenate([np.clip(alb, 0, 1), np.clip(ra, 0, 1)[..., None]], -1)
    D = np.stack([normal[..., 0] * 0.5 + 0.5, normal[..., 1] * 0.5 + 0.5, np.clip(ao, 0, 1), np.clip(h, 0, 1)], -1)
    return (A * 255 + 0.5).astype(np.uint8), (D * 255 + 0.5).astype(np.uint8)

def col(*c): return np.array(c, np.float32) / 255.0
def mixc(a, b, t): return a * (1 - t[..., None]) + b * t[..., None]
def ramp(t, stops):
    """stops: list of (pos, colour)"""
    out = np.zeros(t.shape + (3,), np.float32)
    for i in range(len(stops) - 1):
        p0, c0 = stops[i]; p1, c1 = stops[i + 1]
        m = (t >= p0) & (t <= p1)
        u = np.clip((t - p0) / (p1 - p0 + 1e-9), 0, 1)
        out = np.where(m[..., None], mixc(np.broadcast_to(c0, out.shape), np.broadcast_to(c1, out.shape), u), out)
    out = np.where((t < stops[0][0])[..., None], stops[0][1], out)
    out = np.where((t > stops[-1][0])[..., None], stops[-1][1], out)
    return out

LAYERS = []
def layer(name):
    def deco(fn):
        LAYERS.append((name, fn)); return fn
    return deco

# ---------------------------------------------------------------- ground
@layer("GRASS")
def t_grass():
    h = np.zeros((S, S), np.float32)
    # thousands of short blades as directional strokes
    r = np.random.default_rng(3)
    canvas = np.zeros((S, S), np.float32); tint = np.zeros((S, S), np.float32)
    for i in range(14000):
        x, y = r.random(2) * S; ang = r.normal(-1.57, 0.5); L = r.uniform(6, 16); t = r.random()
        for k in range(int(L)):
            u = k / L
            px = int(x + np.cos(ang) * k) % S; py = int(y + np.sin(ang) * k) % S
            v = 0.5 + 0.5 * u
            if v > canvas[py, px]: canvas[py, px] = v; tint[py, px] = t
    h = blur(canvas, 1) * 0.8 + fbm(6, 4, 4) * 0.2
    base = ramp(tint, [(0, col(38, 70, 26)), (0.5, col(64, 104, 38)), (0.85, col(92, 122, 50)), (1, col(120, 128, 66))])
    clover = spec_noise(10, 20, 5)
    dry = fbm(3, 3, 6)
    alb = base * (0.45 + 0.75 * canvas[..., None])
    alb = mixc(alb, col(96, 96, 52) * (0.5 + 0.6 * canvas[..., None]), np.clip((dry - 0.62) * 3, 0, 0.6))
    alb = mixc(alb, col(50, 92, 36), np.clip((clover - 0.7) * 4, 0, 0.5))
    return pack(alb, 0.85 - 0.2 * canvas, h, 4)

@layer("SOIL")
def t_soil():
    n = fbm(8, 5, 11); F1, F2, ID = worley(48, 12)
    clods = np.clip(1 - F1 * 1.6, 0, 1) ** 2
    h = n * 0.6 + clods * 0.5
    alb = ramp(n, [(0, col(28, 20, 15)), (0.5, col(52, 38, 27)), (1, col(78, 60, 42))])
    # bark mulch chips
    F1b, F2b, IDb = worley(28, 13, 1.0)
    chip = (F2b - F1b) > 0.12
    alb = np.where(chip[..., None] & (IDb[..., None] > 0.55), mixc(alb, col(96, 62, 36), np.full((S, S), 0.6)), alb)
    alb *= (0.7 + 0.5 * clods[..., None])
    return pack(alb, 0.95 - 0.1 * clods, h, 6)

@layer("GRAVEL")
def t_gravel():
    F1, F2, ID = worley(40, 21, 1.0)
    edge = np.clip((F2 - F1) * 4, 0, 1)
    dome = np.sqrt(np.clip(edge, 0, 1))
    h = dome * 0.9 + fbm(30, 3, 22) * 0.1
    tone = ID
    alb = ramp(tone, [(0, col(120, 108, 92)), (0.3, col(168, 152, 128)), (0.6, col(140, 128, 116)), (0.8, col(190, 176, 150)), (1, col(110, 96, 82))])
    alb *= (0.35 + 0.75 * dome[..., None])
    return pack(alb, 0.7 + 0.2 * (1 - dome), h, 8)

@layer("BRICK")
def t_brick():
    rows = 16; cols = 4   # bricks per tile (215 x 65mm-ish proportion)
    gy = yy * rows; row = np.floor(gy)
    gx = xx * cols + (row % 2) * 0.5
    cx = np.floor(gx); fx = gx - cx; fy = gy - row
    jx = np.minimum(fx, 1 - fx) * 4.0; jy = np.minimum(fy, 1 - fy)
    mort = np.clip(np.minimum(jx, jy) * 14 - 0.6, 0, 1)
    bid = ((cx * 12.9898 + row * 78.233) * 43758.5453) % 1.0
    n = fbm(12, 4, 41); grit = spec_noise(90, 250, 42)
    alb = ramp(bid, [(0, col(120, 56, 38)), (0.35, col(150, 70, 46)), (0.6, col(132, 82, 58)), (0.8, col(104, 48, 36)), (1, col(160, 96, 64))])
    alb *= (0.8 + 0.3 * n[..., None]) * (0.85 + 0.2 * grit[..., None])
    alb = mixc(col(150, 142, 128) * (0.8 + 0.2 * grit[..., None]), alb, mort)
    h = mort * (0.85 + 0.15 * n) + grit * 0.05
    return pack(alb, 0.88, h, 7)

@layer("PLANK")
def t_plank():
    # shiplap / timber, horizontal, neutral grey-brown so vertex tint can paint it
    nb = 8; gy = yy * nb; b = np.floor(gy); fy = gy - b
    grain = spec_noise(1, 4, 61, aniso=(0.3, 8)) * 0.5 + spec_noise(6, 40, 62, aniso=(0.3, 10)) * 0.5
    lap = np.clip(fy * 1.2, 0, 1); edge = np.clip((1 - fy) * 30, 0, 1) * np.clip(fy * 60, 0, 1)
    h = lap * edge * (0.9 + 0.1 * grain)
    v = 0.62 + 0.3 * grain + ((b * 7.7) % 1.0) * 0.08
    alb = np.stack([v, v * 0.96, v * 0.9], -1) * (0.6 + 0.4 * edge[..., None])
    return pack(alb, 0.85, h, 4)

@layer("BARK")
def t_bark():
    ridges = spec_noise(4, 12, 71, aniso=(3, 0.25))
    cracks = spec_noise(10, 30, 72, aniso=(4, 0.4))
    h = np.clip(ridges * 0.8 + cracks * 0.3, 0, 1) ** 1.3
    lich = np.clip((fbm(5, 4, 73) - 0.62) * 4, 0, 1)
    alb = ramp(h, [(0, col(26, 22, 18)), (0.4, col(62, 54, 44)), (1, col(104, 94, 80))])
    alb = mixc(alb, col(124, 140, 100), lich * 0.6)
    return pack(alb, 0.92, h, 10)

def leaf_mask(px, py, cx, cy, ang, L, W, tip=1.0):
    """smooth leaf (lens) shape: returns coverage and local coords (u along, v across)"""
    ca, sa = np.cos(ang), np.sin(ang)
    dx = px - cx; dy = py - cy
    u = (dx * ca + dy * sa) / L        # 0 at base .. 1 at tip
    v = (-dx * sa + dy * ca) / W
    prof = np.sin(np.clip(u, 0, 1) * np.pi) ** (0.65 * tip)
    d = np.abs(v) - prof * 0.5
    cov = np.clip(-d * W * 1.5, 0, 1) * ((u > 0) & (u < 1))
    return cov, u, v

@layer("HEDGE")
def t_hedge():
    # dense privet: overlapping small glossy leaves with deep shadowed gaps
    r = np.random.default_rng(81)
    hgt = np.zeros((S, S), np.float32); alb = np.zeros((S, S, 3), np.float32); rough = np.full((S, S), 0.9, np.float32)
    alb[:] = col(10, 18, 8); hgt[:] = 0
    for i in range(2600):
        cx, cy = r.random(2) * S; ang = r.random() * 6.283; L = r.uniform(14, 24); W = L * r.uniform(0.38, 0.5)
        layerz = r.random()
        x0, x1 = int(cx - L) , int(cx + L); y0, y1 = int(cy - L), int(cy + L)
        ys = np.arange(y0, y1) % S; xs = np.arange(x0, x1) % S
        py, px = np.mgrid[y0:y1, x0:x1].astype(np.float32)
        cov, u, v = leaf_mask(px, py, cx - np.cos(ang) * L * 0.5, cy - np.sin(ang) * L * 0.5, ang, L, W)
        z = layerz * 0.7 + 0.3 * (1 - np.abs(v) * 2) * cov
        sub = hgt[np.ix_(ys, xs)]
        m = (cov > 0.5) & (z > sub)
        shade = 0.55 + 0.45 * layerz
        tone = r.uniform(0.75, 1.15)
        c = np.array([46, 78, 30], np.float32) / 255 * tone * shade
        vein = np.exp(-(v * 14) ** 2) * 0.25
        cc = c[None, None, :] * (1 + vein[..., None] - 0.25 * np.abs(v[..., None]))
        a = alb[np.ix_(ys, xs)]; a[m] = cc[m]; alb[np.ix_(ys, xs)] = a
        sub[m] = z[m]; hgt[np.ix_(ys, xs)] = sub
        rr = rough[np.ix_(ys, xs)]; rr[m] = 0.45; rough[np.ix_(ys, xs)] = rr
    return pack(alb, rough, hgt, 6, ao=np.clip(0.25 + hgt * 1.0, 0, 1))

def card_atlas(draw_fns, seed):
    """2x2 atlas of alpha-cutout cards; draw_fn(px,py,size,rng) -> (rgb, alpha, height)"""
    alb = np.zeros((S, S, 3), np.float32); A = np.zeros((S, S), np.float32); H = np.zeros((S, S), np.float32)
    h2 = S // 2
    for k, fn in enumerate(draw_fns):
        ox, oy = (k % 2) * h2, (k // 2) * h2
        py, px = np.mgrid[0:h2, 0:h2].astype(np.float32)
        c, a, h = fn(px, py, h2, np.random.default_rng(seed + k))
        alb[oy:oy + h2, ox:ox + h2] = c; A[oy:oy + h2, ox:ox + h2] = a; H[oy:oy + h2, ox:ox + h2] = h
    # bleed colour into transparent texels so mips don't halo dark
    filled = alb.copy(); m = A > 0.05
    for _ in range(12):
        avg = (np.roll(filled, 1, 0) + np.roll(filled, -1, 0) + np.roll(filled, 1, 1) + np.roll(filled, -1, 1)) / 4
        filled = np.where(m[..., None], filled, avg)
    return filled, A, H

def sprig(px, py, n, rng, leaf_col, Lr, Wr, nleaf, stem_col=(70, 60, 40), spread=0.9, tipr=1.0, glossy=0.5):
    c = np.zeros((n, n, 3), np.float32); a = np.zeros((n, n), np.float32); h = np.zeros((n, n), np.float32)
    # central stem from bottom centre upwards, curving
    sx, sy = n * 0.5, n * 0.98; ex, ey = n * 0.5 + rng.uniform(-0.1, 0.1) * n, n * 0.08
    for i in range(nleaf):
        t = (i + 0.5) / nleaf
        bx = sx + (ex - sx) * t; by = sy + (ey - sy) * t
        side = 1 if i % 2 else -1
        ang = -np.pi / 2 + side * spread * (1.1 - 0.6 * t) + rng.normal(0, 0.15)
        L = n * Lr * (1.05 - 0.45 * t) * rng.uniform(0.85, 1.1); W = L * Wr
        cov, u, v = leaf_mask(px, py, bx, by, ang, L, W, tipr)
        z = 0.3 + 0.7 * t * 0.3 + (1 - np.abs(v) * 2) * 0.4
        m = cov > a * 0.999
        tone = rng.uniform(0.8, 1.15)
        lc = np.array(leaf_col, np.float32) / 255 * tone
        light = 0.75 + 0.35 * (-v * side) + 0.25 * u
        vein = np.exp(-(v * 16) ** 2) * 0.3
        cc = lc[None, None, :] * (light + vein)[..., None]
        c = np.where(m[..., None] & (cov > 0.01)[..., None], cc, c)
        h = np.where(m & (cov > 0.01), z * cov, h)
        a = np.maximum(a, cov)
    # stem
    d = np.abs((px - sx) - (ex - sx) * np.clip((sy - py) / (sy - ey), 0, 1))
    stem = np.clip(1.6 - d, 0, 1) * (py > ey) * (py < sy)
    c = np.where((stem > a)[..., None], np.array(stem_col, np.float32) / 255, c)
    a = np.maximum(a, stem); h = np.maximum(h, stem * 0.3)
    return c, a, h

@layer("LEAVES")
def t_leaves():
    fns = [lambda px, py, n, r: sprig(px, py, n, r, (52, 86, 34), 0.18, 0.42, 22, spread=1.1),          # privet
           lambda px, py, n, r: sprig(px, py, n, r, (40, 78, 36), 0.42, 0.36, 9, spread=0.8),            # laurel
           lambda px, py, n, r: sprig(px, py, n, r, (66, 98, 40), 0.22, 0.6, 16, spread=1.2, tipr=0.6),  # hawthorn-ish
           lambda px, py, n, r: sprig(px, py, n, r, (70, 104, 44), 0.3, 0.5, 12, spread=0.95)]           # apple
    c, a, h = card_atlas(fns, 90)
    return pack(c, a, h, 3, ao=np.clip(0.5 + h, 0, 1))

@layer("ROOF")
def t_roof():
    rows = 10; cols = 8
    gy = yy * rows; row = np.floor(gy); gx = xx * cols + (row % 2) * 0.5; cx = np.floor(gx)
    fx = gx - cx; fy = gy - row
    tid = ((cx * 12.9 + row * 78.2) * 437.5) % 1.0
    lap = fy ** 0.7
    gap = np.clip(np.minimum(fx, 1 - fx) * 50, 0, 1)
    h = lap * gap
    alb = ramp(tid, [(0, col(90, 48, 36)), (0.5, col(118, 62, 44)), (1, col(80, 50, 42))]) * (0.5 + 0.6 * h[..., None])
    moss = np.clip((fbm(8, 3, 121) - 0.64) * 4, 0, 1)
    alb = mixc(alb, col(80, 90, 50), moss * 0.6)
    return pack(alb, 0.8, h, 6)

@layer("STONE")
def t_stone():
    n = fbm(4, 6, 131); F1, F2, ID = worley(6, 132)
    cr = np.clip((F2 - F1) * 10, 0, 1)
    h = n * 0.7 + cr * 0.3
    alb = ramp(n, [(0, col(96, 94, 88)), (0.5, col(140, 136, 126)), (1, col(176, 170, 156))]) * (0.75 + 0.25 * cr[..., None])
    lich = np.clip((fbm(12, 4, 133) - 0.6) * 4, 0, 1)
    alb = mixc(alb, col(150, 160, 104), lich * 0.5)
    return pack(alb, 0.85, h, 6)


# ---------------------------------------------------------------- Byway additions
@layer("TARMAC")
def t_tarmac():
    # rural chip-seal: dark binder with embedded grey/brown stone chips, patched and polished
    F1, F2, ID = worley(90, 301, 1.0)
    chip = np.clip((F2 - F1) * 6, 0, 1) ** 0.6
    grit = spec_noise(120, 250, 302)
    patch = fbm(2, 3, 303); wear = fbm(6, 4, 304)
    tone = ramp(ID, [(0, col(46, 46, 46)), (0.4, col(70, 68, 64)), (0.7, col(92, 88, 82)), (1, col(58, 56, 54))])
    alb = mixc(np.zeros((S, S, 3)) + col(26, 26, 27), tone, chip * 0.8)
    alb *= (0.85 + 0.25 * grit[..., None])
    alb = mixc(alb, alb * 0.72, np.clip((patch - 0.6) * 6, 0, 1))          # darker newer patching
    alb = mixc(alb, alb * 1.25, np.clip((wear - 0.55) * 3, 0, 0.6))       # polished pale wear
    h = chip * 0.7 + grit * 0.3
    return pack(alb, 0.78 - 0.15 * chip, h, 6)

@layer("PLOUGH")
def t_plough():
    # ploughed furrows running along v; clods and stones
    v = yy * 24
    fur = 0.5 + 0.5 * np.sin(v * 2 * np.pi + spec_noise(1, 4, 311) * 1.5)
    n = fbm(10, 5, 312); F1, F2, ID = worley(60, 313)
    clod = np.clip(1 - F1 * 1.8, 0, 1)
    h = fur * 0.6 + clod * 0.25 + n * 0.15
    alb = ramp(n * 0.6 + fur * 0.4, [(0, col(40, 29, 20)), (0.5, col(70, 52, 36)), (1, col(104, 82, 60))])
    stones = (F1 < 0.12) & (ID > 0.8)
    alb = np.where(stones[..., None], col(150, 140, 120), alb)
    alb *= (0.65 + 0.45 * h[..., None])
    return pack(alb, 0.95, h, 8)

@layer("WHEAT")
def t_wheat():
    # ripe cereal seen at a glance: dense stalks (along v) with ears, gold with green-brown depths
    r = np.random.default_rng(321)
    canvas = np.zeros((S, S), np.float32); tint = np.zeros((S, S), np.float32)
    for i in range(9000):
        x, y = r.random(2) * S; ang = -1.5708 + r.normal(0, 0.12); L = r.uniform(18, 40); t = r.random()
        for k in range(int(L)):
            u = k / L
            px = int(x + np.cos(ang) * k) % S; py = int(y + np.sin(ang) * k) % S
            val = 0.35 + 0.65 * u + (0.25 if u > 0.75 else 0)
            if val > canvas[py, px]: canvas[py, px] = val; tint[py, px] = t
    h = blur(canvas, 1)
    alb = ramp(tint, [(0, col(150, 116, 52)), (0.5, col(196, 160, 82)), (1, col(214, 184, 110))]) * (0.3 + 0.8 * h[..., None])
    return pack(alb, 0.8, h, 4)

@layer("DRYSTONE")
def t_drystone():
    # coursed limestone walling: irregular flat stones in rough rows, dark voids between
    rows = 7
    gy = yy * rows + spec_noise(1, 3, 331) * 0.4
    row = np.floor(gy); fy = gy - row
    off = (row * 0.618) % 1.0
    widths = spec_noise(1, 2, 332)
    gx = xx * 6 + off + spec_noise(2, 6, 336) * 0.5
    cx = np.floor(gx); fx = gx - cx
    sid = ((cx * 12.9898 + row * 78.233) * 43758.5453) % 1.0
    ex = np.minimum(fx, 1 - fx) * 3; ey = np.minimum(fy, 1 - fy) * 1.6
    edge = np.clip(np.minimum(ex, ey) * 14 * (0.7 + 0.6 * fbm(16, 3, 333)), 0, 1)
    n = fbm(8, 5, 334)
    h = edge ** 0.5 * (0.75 + 0.25 * n)
    alb = ramp(sid * 0.7 + n * 0.3, [(0, col(120, 112, 96)), (0.4, col(164, 154, 132)), (0.7, col(186, 176, 150)), (1, col(140, 128, 108))])
    lich = np.clip((fbm(14, 4, 335) - 0.6) * 4, 0, 1)
    alb = mixc(alb, col(170, 176, 120), lich * 0.5)
    alb = mixc(np.zeros((S, S, 3)) + col(30, 28, 24), alb, edge)
    return pack(alb, 0.9, h, 9)

@layer("RENDER")
def t_render():
    # lime-washed render over rubble: soft undulation, hairline cracks, grime low down
    n = fbm(3, 5, 341); g = spec_noise(60, 200, 342)
    F1, F2, ID = worley(5, 343); crack = np.clip(1 - (F2 - F1) * 90, 0, 1) * 0.12
    v = 0.86 + 0.08 * n + 0.04 * g - crack * 0.3
    grime = np.clip((yy - 0.7) * 3, 0, 1) * 0.15 * (0.5 + n)
    alb = np.stack([v, v * 0.98, v * 0.93], -1) * (1 - grime[..., None])
    return pack(alb, 0.92, n * 0.5 + g * 0.2 - crack, 3)

@layer("SLATE")
def t_slate():
    rows = 12; cols = 7
    gy = yy * rows; row = np.floor(gy); gx = xx * cols + (row % 2) * 0.5; cx = np.floor(gx)
    fx = gx - cx; fy = gy - row
    tid = ((cx * 12.9 + row * 78.2) * 437.5) % 1.0
    lap = fy ** 0.5
    gap = np.clip(np.minimum(fx, 1 - fx) * 60, 0, 1)
    h = lap * gap
    alb = ramp(tid, [(0, col(52, 56, 62)), (0.5, col(72, 76, 82)), (1, col(60, 60, 66))]) * (0.6 + 0.5 * h[..., None])
    moss = np.clip((fbm(8, 3, 351) - 0.66) * 4, 0, 1)
    alb = mixc(alb, col(110, 120, 70), moss * 0.5)
    return pack(alb, 0.55, h, 5)

@layer("THATCH")
def t_thatch():
    s = spec_noise(2, 6, 361, aniso=(8, 0.3)) * 0.4 + spec_noise(20, 90, 362, aniso=(10, 0.2)) * 0.6
    n = fbm(3, 4, 363)
    h = s
    alb = ramp(s * 0.7 + n * 0.3, [(0, col(70, 56, 34)), (0.5, col(132, 108, 66)), (1, col(176, 150, 96))])
    return pack(alb, 0.95, h, 6)

@layer("METAL")
def t_metal():
    # corrugated sheet (barns) running along u; weathered, rust streaks
    c = 0.5 + 0.5 * np.sin(xx * 2 * np.pi * 16)
    rust = np.clip((fbm(4, 4, 371, aniso=(1, 0.3)) - 0.55) * 3, 0, 1)
    alb = mixc(np.zeros((S, S, 3)) + col(120, 126, 124), col(120, 66, 40), rust * 0.7) * (0.7 + 0.3 * c[..., None])
    return pack(alb, 0.6 + 0.3 * rust, c, 4)

def treecard(px, py, n, rng, kind):
    c = np.zeros((n, n, 3), np.float32); a = np.zeros((n, n), np.float32); h = np.zeros((n, n), np.float32)
    # a leafy spray: many leaves on twigs radiating from the lower centre
    cols = {"oak": (58, 84, 34), "ash": (74, 102, 44), "beech": (70, 96, 38), "willow": (92, 116, 64)}
    base = np.array(cols[kind], np.float32) / 255
    cx0, cy0 = n * 0.5, n * 0.95
    nlv = {"oak": 260, "ash": 380, "beech": 300, "willow": 420}[kind]
    for i in range(nlv):
        ang = -np.pi / 2 + rng.normal(0, 0.75); rr = n * np.sqrt(rng.uniform(0.02, 1.0)) * 0.62; cy0 = n * 0.6
        bx = cx0 + np.cos(ang) * rr; by = cy0 + np.sin(ang) * rr
        if by < 4 or bx < 4 or bx > n - 4: continue
        if kind == "oak": L = n * rng.uniform(0.09, 0.14); W = L * 0.6; tip = 0.5
        elif kind == "ash": L = n * rng.uniform(0.07, 0.11); W = L * 0.38; tip = 1.0
        elif kind == "beech": L = n * rng.uniform(0.08, 0.12); W = L * 0.62; tip = 0.8
        else: L = n * rng.uniform(0.09, 0.14); W = L * 0.16; tip = 1.0
        la = ang + rng.normal(0, 0.9)
        cov, u, v = leaf_mask(px, py, bx, by, la, L, W, tip)
        if kind == "oak":
            lob = 1 - 0.35 * (0.5 + 0.5 * np.cos(u * np.pi * 7))
            cov = cov * (np.abs(v) < 0.5 * lob)
        layerz = rng.random()
        tone = rng.uniform(0.7, 1.25)
        light = 0.7 + 0.45 * layerz + 0.2 * (-v)
        cc = base[None, None, :] * tone * light[..., None]
        m = (cov > 0.4) & (layerz * 0.8 + 0.2 > h)
        c = np.where(m[..., None], cc, c); h = np.where(m, layerz * 0.8 + 0.2, h); a = np.maximum(a, (cov > 0.4).astype(np.float32))
    return c, a, h

@layer("TREELEAF")
def t_treeleaf():
    c, a, h = card_atlas([lambda px, py, n, r: treecard(px, py, n, r, "oak"), lambda px, py, n, r: treecard(px, py, n, r, "ash"),
                          lambda px, py, n, r: treecard(px, py, n, r, "beech"), lambda px, py, n, r: treecard(px, py, n, r, "willow")], 400)
    return pack(c, a, h, 3, ao=np.clip(0.45 + h * 0.8, 0, 1))


@layer("PLATE")
def t_plate():
    # UK number plates: 4 crisp horizontal bands in a 512x512 atlas
    # Band 0 (y 0..128):   Model X front white  "OP26 SHR"
    # Band 1 (y 128..256): Model X rear yellow  "OP26 SHR"
    # Band 2 (y 256..384): Traffic front white  "GL24 BWD"
    # Band 3 (y 384..512): Traffic rear yellow  "GL24 BWD"
    from PIL import ImageDraw, ImageFont
    img = Image.new("RGB", (S, S), (242, 243, 238))
    draw = ImageDraw.Draw(img)
    font_paths = [
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
    ]
    font = None
    for fp in font_paths:
        if os.path.exists(fp):
            font = ImageFont.truetype(fp, 74)
            break
    if font is None:
        font = ImageFont.load_default()

    bands = [
        (0,   (246, 247, 242), "OP26 SHR", True),
        (128, (244, 198, 26),  "OP26 SHR", True),
        (256, (244, 245, 240), "GL24 BWD", False),
        (384, (242, 194, 24),  "GL24 BWD", False),
    ]
    for y0, bg, text, green_ev in bands:
        draw.rectangle([0, y0, S - 1, y0 + 127], fill=bg)
        # crisp thin black outer surround + subtle inner border
        draw.rectangle([4, y0 + 4, S - 5, y0 + 123], outline=(24, 24, 24), width=4)
        # UK zero-emission green flash on left edge for the Model X (authentic UK EV plate!)
        x_start = 10
        if green_ev:
            draw.rectangle([8, y0 + 8, 42, y0 + 119], fill=(16, 132, 68))
            x_start = 46
        # draw registration slightly condensed/tall like Charles Wright UK plate font
        # render text on a temp canvas and stretch slightly taller for UK plate proportions
        tw_box = draw.textbbox((0, 0), text, font=font)
        tw = tw_box[2] - tw_box[0]
        th = tw_box[3] - tw_box[1]
        tmp = Image.new("RGBA", (tw + 20, th + 20), (0, 0, 0, 0))
        td = ImageDraw.Draw(tmp)
        td.text((10 - tw_box[0], 10 - tw_box[1]), text, fill=(14, 14, 14, 255), font=font)
        avail_w = (S - 16) - x_start
        target_w = min(avail_w - 16, int(tw * 0.96))
        target_h = 84
        tmp = tmp.resize((target_w, target_h), Image.LANCZOS)
        px = x_start + (avail_w - target_w) // 2
        py = y0 + (128 - target_h) // 2
        img.paste(tmp, (px, py), tmp)
        # subtle fixing screw caps
        for sx in (x_start + 18, S - 26):
            draw.ellipse([sx - 4, y0 + 60, sx + 4, y0 + 68], fill=(bg[0] - 28, bg[1] - 28, bg[2] - 24), outline=(40, 40, 40))

    alb = np.asarray(img, np.float32) / 255.0
    h = np.full((S, S), 0.5, np.float32)
    return pack(alb, 0.22, h, 0.5, ao=np.ones((S, S), np.float32))


def main():
    out_a = []; out_d = []; names = []
    only = sys.argv[1:]
    for name, fn in LAYERS:
        print("baking", name, flush=True)
        a, d = fn()
        assert a.shape == (S, S, 4) and d.shape == (S, S, 4), name
        out_a.append(a); out_d.append(d); names.append(name)
    A = np.stack(out_a); D = np.stack(out_d)
    raw = A.tobytes() + D.tobytes()
    comp = zlib.compress(raw, 9)
    os.makedirs(os.path.join(ROOT, "assets"), exist_ok=True)
    with open(os.path.join(ROOT, "assets", "shire.pak"), "wb") as f:
        f.write(b"HRPK" + struct.pack("<IIIII", 1, S, S, len(names), len(raw)))
        f.write(comp)
    with open(os.path.join(ROOT, "src", "by_layers.h"), "w") as f:
        f.write("/* generated by tools/genassets.py - texture-array layers in assets/shire.pak */\n#pragma once\nenum {\n")
        for i, n in enumerate(names): f.write("    L_%s = %d,\n" % (n, i))
        f.write("    L_COUNT = %d\n};\n" % len(names))
    # contact sheets
    cols = 6; rows = (len(names) + cols - 1) // cols; th = 192
    for tag, arr, fn in (("albedo", A, lambda x: x[..., :3]), ("alpha_rough", A, lambda x: np.repeat(x[..., 3:4], 3, -1)), ("detail", D, lambda x: x[..., :3])):
        sheet = Image.new("RGB", (cols * th, rows * th), (40, 0, 40))
        for i in range(len(names)):
            im = Image.fromarray(fn(arr[i])).resize((th, th), Image.LANCZOS)
            sheet.paste(im, ((i % cols) * th, (i // cols) * th))
        sheet.save(os.path.join(ROOT, "assets", "preview_%s.png" % tag))
    print("wrote %d layers, %.1f MB raw, %.1f MB compressed" % (len(names), len(raw) / 1e6, len(comp) / 1e6))

if __name__ == "__main__":
    main()
