import argparse
import json
import struct
from pathlib import Path
from schema_index import Memory

parser = argparse.ArgumentParser()
parser.add_argument('owner')
parser.add_argument('--out', type=Path, required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parent
cache = json.loads((root / 'fielddump-classes.json').read_text(encoding='utf-8-sig'))
classes = dict(zip(cache['names'], cache['addresses']))
memory = Memory(cache['processId'])
try:
    memory.validate_start(cache['processStartUtcTicks'])
    klass = int(classes[args.owner], 16)
    pool = memory.q(klass + 0x168)
    count = struct.unpack('<I', memory.read(pool + 60, 4))[0]
    if not 1 < count <= 65535:
        raise ValueError('Invalid pool size')
    slots = memory.read(pool + 72, count * 8)
    tags = memory.read(memory.q(pool + 8) + 4, count)
    this_index = struct.unpack('<H', memory.read(klass + 0x19a, 2))[0]
    name_index = (struct.unpack_from('<Q', slots, this_index * 8)[0] >> 16) & 65535
    if memory.symbol(pool, name_index) != args.owner:
        raise ValueError('Class identity mismatch')
    symbols = {}
    for index, tag in enumerate(tags):
        if tag == tags[name_index]:
            try:
                symbols[str(index)] = memory.symbol(pool, index)
            except (ValueError, UnicodeError):
                pass
    memory.validate_start(cache['processStartUtcTicks'])
finally:
    memory.close()
args.out.mkdir(parents=True, exist_ok=False)
(args.out / 'symbols.json').write_text(json.dumps(symbols, indent=2), encoding='utf-8')
(args.out / 'constant-pool.slots').write_bytes(slots)
(args.out / 'constant-pool.tags').write_bytes(tags)
(args.out / 'identity.json').write_text(json.dumps({'owner': args.owner, 'processId': cache['processId'], 'processStartUtcTicks': cache['processStartUtcTicks'], 'klass': hex(klass)}, indent=2), encoding='utf-8')
print(f'{args.owner}: {count} slots, {len(symbols)} symbols')
