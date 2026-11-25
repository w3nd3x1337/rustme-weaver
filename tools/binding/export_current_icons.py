import ctypes as c
import argparse
import json
import struct
from pathlib import Path
from current_layout import Layout

ROOT = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser()
parser.add_argument('--session', type=Path, default=ROOT / 'bin/FreeCum/Release/session.json')
parser.add_argument('--out', type=Path, default=ROOT / 'tools/binding/icons.txt')
args = parser.parse_args()
session = json.loads(args.session.read_text(encoding='utf-8-sig'))
l = Layout(session['sourceDump'])

class Region(c.Structure):
    _fields_ = [('base', c.c_uint64), ('allocation', c.c_uint64), ('allocation_protect', c.c_uint32),
                ('alignment', c.c_uint32), ('size', c.c_uint64), ('state', c.c_uint32),
                ('protect', c.c_uint32), ('kind', c.c_uint32), ('padding', c.c_uint32)]

def regions():
    query = l.memory.k.VirtualQueryEx
    query.argtypes = [c.c_void_p, c.c_void_p, c.POINTER(Region), c.c_size_t]
    query.restype = c.c_size_t
    address = 0
    while address < 0x7fffffffffff:
        info = Region()
        if not query(l.memory.handle, address, c.byref(info), c.sizeof(info)):
            break
        if info.base + info.size <= address:
            break
        address = info.base + info.size
        if info.state == 0x1000 and info.kind == 0x20000 and not info.protect & 0x100 and info.protect & 0xff not in (0, 1, 0x10):
            yield info.base, info.size

def text(obj):
    if l.name(obj) != 'java/lang/String':
        raise ValueError('Not String')
    coder = l.number(obj + 16, '<B')
    data = l.number(obj + 20) << 3
    count = l.number(data + 12)
    if coder > 1 or count > 2048:
        raise ValueError('Invalid string')
    return l.memory.read(data + 16, count).decode('utf-16-le' if coder else 'latin1') if count else ''

rows = {}
markers = [struct.pack('<I', l.classes[name] >> 3) for name in
           ('java/util/LinkedHashMap$Entry', 'java/util/HashMap$Node', 'java/util/HashMap$TreeNode', 'java/util/concurrent/ConcurrentHashMap$Node')
           if name in l.classes]
try:
    for base, size in regions():
        for offset in range(0, size, 4 * 1024 * 1024):
            amount = min(4 * 1024 * 1024, size - offset)
            try:
                block = l.memory.read(base + offset, amount)
            except ValueError:
                continue
            candidates = []
            for marker in markers:
                pos = -1
                while True:
                    pos = block.find(marker, pos + 1)
                    if pos < 0:
                        break
                    if pos >= 8 and not (base + offset + pos - 8) & 7:
                        candidates.append(base + offset + pos - 8)
            for node in candidates:
                try:
                    key = l.ref(node, 'key')
                    holder = l.ref(node, 'val' if l.name(node) == 'java/util/concurrent/ConcurrentHashMap$Node' else 'value')
                    if not key or not holder or l.name(key) != 'rustme/5400454518' or l.name(holder) != 'rustme/35522527732108':
                        continue
                    sprite = l.ref(holder, 'abstract')
                    if l.name(sprite) != 'rustme/7898430090737':
                        continue
                    parts = [text(l.ref(key, field)) for field in ('abstract', 'assert')]
                    path = next((v for v in parts if '/' in v), '')
                    if not path.endswith('.png'):
                        continue
                    atlas = l.scalar(sprite, 'break', '<I')
                    uv = {field: l.scalar(sprite, field, '<f') for field in ('abstract', 'assert', 'boolean', 'byte')}
                    if not 0 < atlas < 100000 or not all(0 <= v <= 1 for v in uv.values()):
                        continue
                    rows[path] = {'atlas': atlas, 'uvFields': uv, 'sprite': hex(sprite)}
                except (ValueError, UnicodeError):
                    pass
    l.memory.validate_start(session['processStartUtcTicks'])
finally:
    l.memory.close()
out = ROOT / 'tools/binding/captures' / f"icons-{session['processId']}.json"
out.write_text(json.dumps({'processId': session['processId'], 'processStartUtcTicks': session['processStartUtcTicks'], 'icons': rows}, indent=2), encoding='utf-8')
identifiers = {}
for path, row in rows.items():
    if not path.startswith('textures/gui/icons/'):
        continue
    name = path[len('textures/gui/icons/'):-4]
    if not name or any(not (ch.isascii() and (ch.islower() or ch.isdigit() or ch == '_')) for ch in name):
        continue
    uv = row['uvFields']
    # Verified against actual GL atlas pixels: boolean/byte are U,
    # abstract/assert are V. Swapping these selects unrelated atlas cells.
    u0, u1 = sorted((uv['boolean'], uv['byte']))
    v0, v1 = sorted((uv['abstract'], uv['assert']))
    if not 0 < u1 - u0 <= .5 or not 0 < v1 - v0 <= .5:
        continue
    identifiers[name] = f"{name} {row['atlas']} {u0:.9f} {v0:.9f} {u1:.9f} {v1:.9f}"
temporary=args.out.with_suffix('.tmp')
temporary.write_text(f"WEAVER_ICONS 2 {session['processId']} {session['processStartUtcTicks']}\n" + '\n'.join(identifiers[n] for n in sorted(identifiers)) + '\n', encoding='utf-8')
temporary.replace(args.out)
print(f'{len(rows)} live icon entries -> {out}')
print('\n'.join(sorted(rows)[:35]))
