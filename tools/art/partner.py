#!/usr/bin/env python3
# The other pilot on the surface (the duo): the mantis astronaut sheets -> src/planet/partner_art.h
#   - the white sheet background is flood-filled out from each cell's edges (the white suit, inside its dark
#     outline, stays); in each cell the biggest figure is kept (neighbouring frames poke in)
#   - a row of walk frames shares one scale, so the bob up and down survives; each frame keeps its lift
#   - one 32-colour palette for everything (k-means weighted toward saturated colours: the green face and the
#     orange eyes survive), frames stored run-length coded (transparent runs are most of a sprite)
# usage: partner.py [height]     writes the header and partner_preview.png next to this script
# Sources in src/: mantis_turnaround_sheet.jpg (standing: front, side (faces left), back), mantis_walk_sheet.jpg
# (walk rows: side x4 facing right, front x5, back x5). The turnaround sheet's bottom row (a turn, not a walk)
# and the back walk's frame 2 (the abdomen swung out: a twitch in a loop) aren't used.
import os, sys
from collections import deque
import numpy as np
from PIL import Image
from scipy import ndimage

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', '..', 'src', 'planet', 'partner_art.h')
WALK = os.path.join(HERE, 'src', 'mantis_walk_sheet.jpg')
TURN = os.path.join(HERE, 'src', 'mantis_turnaround_sheet.jpg')

def cells(x0, x1, y0, y1, n, keep=None):
    w = (x1 - x0) / n
    return [(int(x0 + i * w), y0, int(x0 + (i + 1) * w), y1) for i in range(n) if keep is None or i in keep]

# name, source, cells (each a frame), mirror (so every side view faces right)
SETS = [
    ('STAND_FRONT', TURN, [(10, 30, 318, 560)], False),
    ('STAND_SIDE',  TURN, [(318, 30, 600, 560)], True),
    ('STAND_BACK',  TURN, [(600, 30, 896, 560)], False),
    ('WALK_SIDE',   WALK, cells(0, 768, 48, 415, 4), False),
    ('WALK_FRONT',  WALK, cells(0, 768, 535, 902, 5), False),
    ('WALK_BACK',   WALK, cells(0, 768, 996, 1370, 5, keep=(0, 2, 3, 4)), False),
]

def white(a): mx, mn = a.max(2), a.min(2); return (mn > 222) & ((mx - mn) < 28)

def cut(img, box):
    a = img[box[1]:box[3], box[0]:box[2]]; H, W, _ = a.shape
    cand = white(a); bg = np.zeros((H, W), bool); q = deque()
    for y in range(H):
        for x in range(W):
            if (y in (0, H - 1) or x in (0, W - 1)) and cand[y, x]: bg[y, x] = True; q.append((y, x))
    while q:
        y, x = q.popleft()
        for ny, nx in ((y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)):
            if 0 <= ny < H and 0 <= nx < W and cand[ny, nx] and not bg[ny, nx]: bg[ny, nx] = True; q.append((ny, nx))
    fg = ~bg
    lab, n = ndimage.label(ndimage.binary_dilation(fg, iterations=2))   # the biggest figure (antennae included)
    if n > 1:
        sizes = ndimage.sum(fg, lab, range(1, n + 1)); fg &= lab == (1 + int(np.argmax(sizes)))
    ys, xs = np.where(fg)
    return a, fg, ys.min(), ys.max() + 1, xs.min(), xs.max() + 1

def down(rgb, fg, scale):
    H, W = fg.shape; th, tw = max(1, round(H * scale)), max(1, round(W * scale))
    out = np.zeros((th, tw, 3), int); al = np.zeros((th, tw), bool)
    for j in range(th):
        for i in range(tw):
            ys = slice(int(j * H / th), max(int(j * H / th) + 1, int((j + 1) * H / th)))
            xs = slice(int(i * W / tw), max(int(i * W / tw) + 1, int((i + 1) * W / tw)))
            m = fg[ys, xs]
            if m.mean() < 0.5: continue
            al[j, i] = True; out[j, i] = np.median(rgb[ys, xs][m], axis=0)
    return out, al

def palette(pts, n, iters=20):
    pts = pts.astype(float)
    if len(pts) > 60000: pts = pts[np.random.default_rng(1).choice(len(pts), 60000, replace=False)]
    w = 1 + 3 * (pts.max(1) - pts.min(1)) / 255.
    c = [pts[0]]
    for _ in range(n - 1):
        d = np.min(((pts[:, None, :] - np.array(c)[None]) ** 2).sum(2), 1) * w; c.append(pts[np.argmax(d)])
    c = np.array(c)
    for _ in range(iters):
        lab = np.argmin(((pts[:, None, :] - c[None]) ** 2).sum(2), 1)
        for k in range(n):
            m = lab == k
            if m.any(): c[k] = (pts[m] * w[m, None]).sum(0) / w[m].sum()
    return c.round().astype(int)

def rgb565(c): r, g, b = (int(v) for v in c); v = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); return v or 0x0821

def rle(idx):   # per row: b >= 0x80 skips (b & 0x7F) + 1 clear pixels; b < 0x80 is b + 1 indices that follow
    out = []
    for row in idx:
        x = 0; W = len(row)
        while x < W:
            if row[x] == 0:
                n = 1
                while x + n < W and row[x + n] == 0 and n < 128: n += 1
                out.append(0x80 | (n - 1)); x += n
            else:
                n = 1
                while x + n < W and row[x + n] != 0 and n < 128: n += 1
                out.append(n - 1); out += [int(v) for v in row[x:x + n]]; x += n
    return out

if __name__ == '__main__':
    TH = int(sys.argv[1]) if len(sys.argv) > 1 else 84
    imgs = {p: np.asarray(Image.open(p).convert('RGB')).astype(int) for p in (WALK, TURN)}
    frames = []   # (set, rgb, alpha, lift)
    for name, src, boxes, mirror in SETS:
        cutl = [cut(imgs[src], b) for b in boxes]
        tallest = max(c[3] - c[2] for c in cutl); base = max(c[3] for c in cutl)
        scale = TH / tallest                               # one scale per row: the bob survives
        for a, fg, y0, y1, x0, x1 in cutl:
            rgb, al = down(a[y0:y1, x0:x1], fg[y0:y1, x0:x1], scale)
            if mirror: rgb, al = rgb[:, ::-1], al[:, ::-1]
            frames.append((name, rgb, al, int(round((base - y1) * scale))))
    pal = palette(np.concatenate([f[1][f[2]] for f in frames]), 32)
    pool, table, sets, raw = [], [], {}, 0
    prev = Image.new('RGB', (1100, 3 * (TH + 16) + 10), (70, 90, 60)); px, py, last = 10, 10, None
    for name, rgb, al, lift in frames:
        lab = np.argmin(((rgb[..., None, :] - pal[None, None]) ** 2).sum(3), 2)
        idx = np.where(al, lab + 1, 0)
        h, w = idx.shape
        sets.setdefault(name, [len(table), 0]); sets[name][1] += 1
        table.append((w, h, lift, len(pool))); pool += rle(idx); raw += w * h
        img = np.where(al[..., None], pal[lab], [70, 90, 60]).astype(np.uint8)
        if last and last != name and px > 700: px = 10; py += TH + 16
        prev.paste(Image.fromarray(img), (px, py + TH - h - lift)); px += w + 6; last = name
    L = ['#pragma once',
         '// The other pilot on the surface: the mantis astronaut (tools/art/partner.py made this from the sheets in',
         '// tools/art/src; edit the art, not this). One 32-colour palette (RGB565, index 0 is clear); frames run-length',
         '// coded: per row, b >= 0x80 skips (b & 0x7F) + 1 clear pixels, b < 0x80 is b + 1 indices that follow. Side',
         '// views face right. lift: how far the frame sits above the row\'s ground (the walk\'s bob).',
         '#include <stdint.h>', 'namespace mp {',
         'struct PartnerFrame { uint8_t w, h, lift; uint16_t at; };',
         'static const uint16_t PARTNER_PAL[32] = {' + ', '.join('0x%04X' % rgb565(c) for c in pal) + '};',
         'static const int PARTNER_H = %d;   // a standing pilot, in the art\'s pixels' % TH,
         'static const PartnerFrame PARTNER_FRAMES[%d] = {' % len(table) + ', '.join('{%d, %d, %d, %d}' % t for t in table) + '};',
         'enum : uint8_t { ' + ', '.join('PF_%s = %d, PF_%s_N = %d' % (n, v[0], n, v[1]) for n, v in sets.items()) + ' };',
         'static const uint8_t PARTNER_RLE[%d] = {' % len(pool)]
    for i in range(0, len(pool), 32): L.append('  ' + ', '.join(str(v) for v in pool[i:i + 32]) + ',')
    L += ['};', '}  // namespace mp']
    open(OUT, 'w').write('\n'.join(L) + '\n')
    prev.save(os.path.join(HERE, 'partner_preview.png'))
    print('wrote %s: %d frames, %d bytes coded (%d raw)' % (os.path.normpath(OUT), len(table), len(pool), raw))
