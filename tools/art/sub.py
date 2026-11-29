#!/usr/bin/env python3
# The submarine and its cockpit (the user's art, src/) -> src/core/sub_art.h and src/sea/cockpit_art.h
#   sub_sheet.jpg:        top, front, side (faces right), back, bottom views on white
#   sub_cockpit.jpg:      the canopy from inside; the glass is white (see-through in the game)
#   sub_cockpit_hud.jpg:  the same, with the live instruments' slots white: they become the slot table
# The cockpit is 16:9 and the screen 4:3: the middle 1024 x 768 is used (the far left and right handles go),
# scaled to 320 x 240. Everything is 32-colour indexed (0 = clear) and run-length coded like partner_art.h.
# usage: sub.py      (writes both headers and sub_preview.png next to this script)
import os
import numpy as np
from PIL import Image
from scipy import ndimage
import partner as P

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = lambda f: os.path.join(HERE, 'src', f)
OUT_SUB = os.path.join(HERE, '..', '..', 'src', 'core', 'sub_art.h')
OUT_PIT = os.path.join(HERE, '..', '..', 'src', 'sea', 'cockpit_art.h')
VIEWS = [('TOP', (0, 0, 500, 372), 96), ('FRONT', (528, 0, 896, 352), 64), ('SIDE', (174, 327, 722, 766), 100),
         ('BACK', (15, 778, 433, 1164), 64), ('BOTTOM', (469, 778, 871, 1200), 60)]   # name, box, width in pixels
CROP = (192, 0, 1216, 768)

def white(a): mx, mn = a.max(2), a.min(2); return (mn > 205) & ((mx - mn) < 30)
# The floor under the dash is glass too (the dark grey panels between the struts): below the dash's lip, the
# flat blue-grey and its shadow band go clear; the teal struts and the plum trim stay. In big pieces only.
FLOOR_Y = 698
def floor(a):
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    m = (a.max(2) < 34) & (abs(r - g) < 7) & (b - g >= 2) & (b - g <= 9) & (g >= r)
    m[:FLOOR_Y] = False
    m = ndimage.binary_opening(m, iterations=2)
    lab, n = ndimage.label(m)
    if n:
        sizes = ndimage.sum(m, lab, range(1, n + 1))
        m &= np.isin(lab, 1 + np.where(sizes > 1500)[0])
    return m

def header(name, guard, pal, table, sets, pool, extra):
    L = ['#pragma once', '// %s (tools/art/sub.py made this from the art in tools/art/src; edit the art, not this).' % guard,
         '// 32-colour palette (RGB565, index 0 is clear); run-length coded: per row, b >= 0x80 skips (b & 0x7F) + 1 clear',
         '// pixels, b < 0x80 is b + 1 indices that follow.', '#include <stdint.h>', 'namespace core {' if name == 'SUB' else 'namespace sea {',
         'struct %sFrame { uint16_t w, h; uint32_t at; };' % name.title(),
         'static const uint16_t %s_PAL[32] = {' % name + ', '.join('0x%04X' % P.rgb565(c) for c in pal) + '};',
         'static const %sFrame %s_FRAMES[%d] = {' % (name.title(), name, len(table)) + ', '.join('{%d, %d, %d}' % t for t in table) + '};']
    if sets: L.append('enum : uint8_t { ' + ', '.join('%s_%s = %d' % (name, n, i) for i, n in enumerate(sets)) + ' };')
    L += extra
    L.append('static const uint8_t %s_RLE[%d] = {' % (name, len(pool)))
    for i in range(0, len(pool), 32): L.append('  ' + ', '.join(str(v) for v in pool[i:i + 32]) + ',')
    L += ['};', '}']
    return '\n'.join(L) + '\n'

def quantize(imgs, n=32):
    pal = P.palette(np.concatenate([rgb[al] for rgb, al in imgs]), n)
    out = []
    for rgb, al in imgs:
        lab = np.argmin(((rgb[..., None, :] - pal[None, None]) ** 2).sum(3), 2)
        out.append(np.where(al, lab + 1, 0))
    return pal, out

if __name__ == '__main__':
    # ---- the sub: five views
    sheet = np.asarray(Image.open(SRC('sub_sheet.jpg')).convert('RGB')).astype(int)
    imgs = []
    for name, box, wpx in VIEWS:
        a, fg, y0, y1, x0, x1 = P.cut(sheet, box)                      # (white sheet: partner.cut's test)
        if name == 'BACK':                                             # the sheet shows through the rotors (white between the
            yy = np.arange(fg.shape[0])[:, None]                           # blades): see-through, not white (the dome on top stays)
            fg = fg & ~(white(a) & (yy > y0 + (y1 - y0) * 0.2))
        rgb, al = P.down(a[y0:y1, x0:x1], fg[y0:y1, x0:x1], wpx / (x1 - x0))
        imgs.append((rgb, al))
    pal, idxs = quantize(imgs)
    pool, table = [], []
    for idx in idxs: h, w = idx.shape; table.append((w, h, len(pool))); pool += P.rle(idx)
    open(OUT_SUB, 'w').write(header('SUB', 'The submarine: top, front, side (faces right), back, bottom', pal, table, [v[0] for v in VIEWS], pool, []))
    prev = Image.new('RGB', (560, 130), (20, 30, 40)); x = 6
    for idx in idxs:
        img = np.where(idx[..., None] > 0, pal[np.maximum(idx - 1, 0)], [20, 30, 40]).astype(np.uint8)
        prev.paste(Image.fromarray(img), (x, 6)); x += idx.shape[1] + 8
    # ---- the cockpit: the frame (the glass clear) and the slot table
    a = np.asarray(Image.open(SRC('sub_cockpit.jpg')).convert('RGB')).astype(int)[CROP[1]:CROP[3], CROP[0]:CROP[2]]
    b = np.asarray(Image.open(SRC('sub_cockpit_hud.jpg')).convert('RGB')).astype(int)[CROP[1]:CROP[3], CROP[0]:CROP[2]]
    glass = white(a) | floor(a)
    k = 320 / a.shape[1]
    out = np.zeros((240, 320, 3), int); al = np.zeros((240, 320), bool)
    for j in range(240):
        for i in range(320):
            ys = slice(int(j / k), int((j + 1) / k)); xs = slice(int(i / k), int((i + 1) / k))
            g = glass[ys, xs]
            if g.mean() >= 0.5: continue
            al[j, i] = True; out[j, i] = np.median(a[ys, xs][~g], axis=0)
    ppal, (pidx,) = quantize([(out, al)])
    slot = ndimage.binary_opening(white(b) & ~glass, iterations=2)
    lab, n = ndimage.label(slot)
    slots = []
    for s in ndimage.find_objects(lab):
        x0, x1, y0, y1 = s[1].start * k, s[1].stop * k, s[0].start * k, s[0].stop * k
        if (x1 - x0) * (y1 - y0) < 8: continue
        w, h = x1 - x0, y1 - y0
        slots.append((int(round(x0)), int(round(y0)), max(2, int(round(w))), max(2, int(round(h))), 1 if abs(w - h) < 2.5 and w < 12 else 0))
    slots.sort(key=lambda s: (s[4] == 0, round(s[1] / 6), s[0]))      # round gauges first (by row), then screens
    extra = ['// the live instruments: x, y, w, h (screen pixels), round (a gauge) or not (a screen). In order: the round',
             '// gauges row by row, left to right; then the screens, top to bottom, left to right.',
             'struct CockpitSlot { int16_t x, y, w, h; uint8_t round; };',
             'static const int COCKPIT_SLOTS = %d;' % len(slots),
             'static const CockpitSlot COCKPIT_SLOT[%d] = {' % len(slots) + ', '.join('{%d, %d, %d, %d, %d}' % s for s in slots) + '};']
    pool = P.rle(pidx)
    open(OUT_PIT, 'w').write(header('COCKPIT', 'The sub\'s cockpit, from inside: 320 x 240, the glass clear', ppal, [(320, 240, 0)], [], pool, extra))
    pit = np.where(pidx[..., None] > 0, ppal[np.maximum(pidx - 1, 0)], [40, 90, 120]).astype(np.uint8)
    pit = Image.fromarray(pit)
    from PIL import ImageDraw
    d = ImageDraw.Draw(pit)
    for i, (x, y, w, h, r) in enumerate(slots): d.rectangle([x, y, x + w - 1, y + h - 1], outline=(255, 80, 200))
    big = Image.new('RGB', (660, 380), (10, 10, 10)); big.paste(prev, (0, 0)); big.paste(pit, (0, 136)); big.paste(pit.resize((320, 240)), (0, 136))
    big.save(os.path.join(HERE, 'sub_preview.png'))
    print('wrote sub (%d bytes coded), cockpit (%d bytes coded, %d slots)' % (sum(len(P.rle(i)) for i in idxs), len(pool), len(slots)))
    for i, s in enumerate(slots): print('  slot %2d: x %3d y %3d  %2dx%2d %s' % (i, s[0], s[1], s[2], s[3], 'round' if s[4] else 'screen'))
