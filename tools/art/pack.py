#!/usr/bin/env python3
# Pack the older raw art (RGB565 arrays, byte-per-pixel ship art, the equipment table) into run-length blobs that
# core/artpack unpacks on first use: the same bytes back, a fraction of the flash.
#   python3 tools/art/pack.py        (run from the repo root; re-run after regenerating any of these headers raw)
# The raw headers are kept in tools/art/raw/ (the source of truth for these images, and what the desktop test
# compares the unpacked bytes against: tools/host/art/artpack_test.sh).
import os, re, shutil, struct, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
RAW = os.path.join(ROOT, 'tools', 'art', 'raw')
SRC = os.path.join(ROOT, 'src')
# header, arrays to pack (name -> how it's used: '' plain pointer, or a C cast for 2-D tables)
JOBS = [
    ('space/ship_art.h', {'SHIP_ART': ''}),
    ('space/mantis_body_icon.h', {'MANTIS_BODY_ICON': ''}),
    ('space/mantis_pod_icon.h', {'MANTIS_POD_ICON': ''}),
    ('space/pilot_helmet_art.h', {'PILOT_HELMET': ''}),
    ('space/logos_art.h', {'LOGOS': '(const uint16_t (*)[24 * 24])'}),
    ('space/equipment_art.h', {'EQUIP': '(const EquipArt (*)[4])'}),
    ('space/ships_art.h', {'SHIP_FALCOR_PX': '', 'SHIP_HONEYBEE_PX': '', 'SHIP_MALTESE_PX': '', 'SHIP_GHOST_PX': ''}),
    ('planet/jar_art.h', {'JAR_BACK_565': '', 'JAR_BACK_a': '', 'JAR_FRONT_565': '', 'JAR_FRONT_a': ''}),
]

def rle(syms, width):
    out, i, n = bytearray(), 0, len(syms)
    put = (lambda v: out.append(v)) if width == 1 else (lambda v: out.extend(struct.pack('<H', v)))
    lit = []
    def flush():
        while lit:
            chunk = lit[:128]; del lit[:128]
            out.append(len(chunk) - 1)
            for v in chunk: put(v)
    while i < n:
        j = i
        while j < n and syms[j] == syms[i] and j - i < 130: j += 1
        if j - i >= 3:
            flush(); out.append(0x80 | (j - i - 3)); put(syms[i]); i = j
        else:
            lit.append(syms[i]); i += 1
    flush()
    return bytes(out)

def blob_bytes(data):            # kind 0: a byte stream
    return bytes([0, 0, 0]) + rle(list(data), 1)

def blob_u16(vals):              # kind 1 (a palette, <= 256 colours) or kind 2 (16-bit symbols)
    pal = sorted(set(vals))
    if len(pal) <= 256:
        idx = {v: k for k, v in enumerate(pal)}
        return bytes([1]) + struct.pack('<H', len(pal)) + b''.join(struct.pack('<H', v) for v in pal) + rle([idx[v] for v in vals], 1)
    return bytes([2, 0, 0]) + rle(vals, 2)

def nums(text):
    return [int(t, 0) for t in re.findall(r'0[xX][0-9a-fA-F]+|\d+', text)]

def find_def(s, name):           # the definition: start, the index after its '};', its element type, the initializer text
    m = re.search(r'static const (\w+) ' + name + r'\b[^=]*=\s*\{', s)
    if not m: raise SystemExit('no ' + name)
    depth, k = 0, m.end() - 1
    while True:
        c = s[k]
        if c == '{': depth += 1
        elif c == '}':
            depth -= 1
            if depth == 0: break
        k += 1
    end = s.index(';', k) + 1
    return m.start(), end, m.group(1), s[m.end():k]

def carray(name, data):
    rows = [', '.join(str(b) for b in data[i:i + 32]) for i in range(0, len(data), 32)]
    return 'static const uint8_t %s[%d] = {\n  %s};\n' % (name, len(data), ',\n  '.join(rows))

def main():
    total_raw = total_z = 0
    for rel, arrays in JOBS:
        src = os.path.join(SRC, rel); raw = os.path.join(RAW, os.path.basename(rel))
        if not os.path.exists(raw): shutil.copy(src, raw)          # (first run: the raw header becomes the source)
        s = open(raw).read()
        if '#include "../core/artpack.h"' not in s: s = s.replace('#include <stdint.h>', '#include <stdint.h>\n#include "../core/artpack.h"', 1)
        for name, cast in arrays.items():
            a, b, typ, body = find_def(s, name)
            v = nums(body)
            if name == 'EQUIP':                                    # 9 x 4 x {16 x u16 palette, 816 bytes}
                per = 16 + 816; assert len(v) == 36 * per, len(v)
                data = b''.join(struct.pack('<16H', *v[i * per:i * per + 16]) + bytes(v[i * per + 16:(i + 1) * per]) for i in range(36))
                z, nbytes, ctype = blob_bytes(data), len(data), 'EquipArt'
            elif typ == 'uint16_t':
                z, nbytes, ctype = blob_u16(v), len(v) * 2, 'uint16_t'
            else:
                z, nbytes, ctype = blob_bytes(bytes(v)), len(v), 'uint8_t'
            total_raw += nbytes; total_z += len(z)
            print('%-28s %7d -> %6d bytes' % (name, nbytes, len(z)))
            acc = ('static const %s* %s_p = nullptr;\n'
                   'static inline const %s* %s_get() { return core::artOnce(%s_p, %s_Z, %d); }   // (unpacked on first use)\n'
                   '#define %s (%s%s_get())\n') % (ctype, name, ctype, name, name, name, nbytes, name, cast, name)
            s = s[:a] + carray(name + '_Z', z) + acc + s[b:]
        if rel.endswith('ships_art.h'):                            # the ship records point at their pixels at run time
            for ship in ('FALCOR', 'HONEYBEE', 'MALTESE', 'GHOST'):
                a, b, typ, body = find_def(s, 'SHIP_' + ship)
                rec = s[a:b].replace('static const ShipArt SHIP_%s =' % ship, 'static ShipArt SHIP_%s_rec =' % ship)
                rec = rec.replace('SHIP_%s_PX}' % ship, 'nullptr}')
                rec += ('\nstatic inline const ShipArt& SHIP_%s_get() { if (!SHIP_%s_rec.px) SHIP_%s_rec.px = SHIP_%s_PX; return SHIP_%s_rec; }'
                        % (ship, ship, ship, ship, ship))
                s = s[:a] + rec + s[b:]
        s = s.replace('#pragma once', '#pragma once\n// (packed by tools/art/pack.py from tools/art/raw/%s: edit that, then re-run the packer)' % os.path.basename(rel), 1)
        open(src, 'w').write(s)
    print('total %d -> %d bytes (%.0f KB saved)' % (total_raw, total_z, (total_raw - total_z) / 1024))

main()
