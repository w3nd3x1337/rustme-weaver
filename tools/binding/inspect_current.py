import json
import struct
import sys
from pathlib import Path
from schema_index import Memory

ROOT = Path(__file__).resolve().parent
cache = json.loads((ROOT / 'fielddump-classes.json').read_text(encoding='utf-8-sig'))
classes = dict(zip(cache['names'], (int(a, 16) for a in cache['addresses'])))
reverse = {v: k for k, v in classes.items()}
schemas = {c['name']: c for c in json.loads((ROOT / 'captures/live-offsets-20261122-4220-verified/offsets.json').read_text())['classes']}
memory = Memory(cache['processId'])
memory.validate_start(cache['processStartUtcTicks'])

def u32(address):
    return struct.unpack('<I', memory.read(address, 4))[0]

def oop(address):
    return u32(address) << 3

def typename(obj):
    return reverse.get(u32(obj + 8) << 3, '?')

def dump(obj):
    name = typename(obj)
    print(hex(obj), name)
    cl = schemas.get(name)
    while cl:
        print('CLASS', cl['name'])
        for f in cl['fields']:
            if f['access'] & 8:
                continue
            try:
                address = obj + f['offset']
                if f['type'].startswith(('L', '[')):
                    value = oop(address)
                    out = f'{hex(value)} {typename(value) if value else "null"}'
                else:
                    fmt = {'D': '<d', 'J': '<q', 'F': '<f', 'I': '<i', 'Z': '<B', 'B': '<b', 'S': '<h', 'C': '<H'}[f['type']]
                    out = str(struct.unpack(fmt, memory.read(address, struct.calcsize(fmt)))[0])
                print(hex(f['offset']), f['name'], f['type'], out)
            except (ValueError, KeyError):
                pass
        cl = schemas.get(reverse.get(int(cl['superKlass'], 16)))

try:
    if sys.argv[1].startswith('0x'):
        obj = int(sys.argv[1], 16)
    else:
        k = classes[sys.argv[1]]
        mirror = memory.q(memory.q(k + 0x70))
        print('mirror', hex(mirror))
        obj = oop(mirror + int(sys.argv[2], 0))
    dump(obj)
finally:
    memory.close()
