import argparse
import json
import struct
from pathlib import Path
from schema_index import Memory

class Layout:
    def __init__(self, snapshot):
        self.data = json.loads(Path(snapshot).read_text(encoding='utf-8-sig'))
        cache = json.loads(Path(__file__).with_name('fielddump-classes.json').read_text(encoding='utf-8-sig'))
        if (cache['processId'], cache['processStartUtcTicks']) != (self.data['processId'], self.data['processStartUtcTicks']):
            raise ValueError('Snapshot belongs to another process')
        self.classes = dict(zip(cache['names'], (int(v, 16) for v in cache['addresses'])))
        self.names = {v: k for k, v in self.classes.items()}
        self.schemas = {v['name']: v for v in self.data['classes']}
        self.memory = Memory(cache['processId'])
        self.memory.validate_start(cache['processStartUtcTicks'])

    def number(self, address, fmt='<I'):
        return struct.unpack(fmt, self.memory.read(address, struct.calcsize(fmt)))[0]

    def name(self, obj):
        return self.names.get(self.number(obj + 8) << 3, '?')

    def fields(self, name):
        visited=set()
        for _ in range(32):
            if name in visited:break
            visited.add(name)
            cl = self.schemas.get(name)
            if not cl:
                break
            yield from cl['fields']
            name = self.names.get(int(cl['superKlass'], 16))

    def offset(self, obj, name):
        matches = [f['offset'] for f in self.fields(self.name(obj)) if f['name'] == name and not f['access'] & 8]
        if len(matches) != 1:
            raise ValueError(f'Ambiguous/missing field {self.name(obj)}.{name}')
        return matches[0]

    def ref(self, obj, name):
        return self.number(obj + self.offset(obj, name)) << 3

    def scalar(self, obj, name, fmt):
        return self.number(obj + self.offset(obj, name), fmt)

    def bounds(self, obj):
        values = []
        for ident, rotation in zip(range(237, 243), (61, 47, 3, 55, 41, 28)):
            name = f'$rm$number${ident}'
            if ident in (237, 241):
                raw = self.scalar(obj, name, '<I') | self.scalar(obj, name + 'h', '<I') << 32
            else:
                raw = self.scalar(obj, name, '<Q')
            bits = (raw >> rotation) | ((raw << (64 - rotation)) & ((1 << 64) - 1))
            values.append(struct.unpack('<d', struct.pack('<Q', bits))[0])
        return values

    def array_list(self, obj):
        if self.name(obj) != 'java/util/ArrayList':
            raise ValueError('Not ArrayList')
        size = self.scalar(obj, 'size', '<I')
        data = self.ref(obj, 'elementData')
        if size > 8192 or size > self.number(data + 12):
            raise ValueError('Invalid ArrayList size')
        return [self.number(data + 16 + i * 4) << 3 for i in range(size)]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--snapshot', type=Path, required=True)
    parser.add_argument('--mc', type=lambda v: int(v, 0), required=True)
    args = parser.parse_args()
    layout = Layout(args.snapshot)
    try:
        mc = args.mc
        if layout.name(mc) != 'rustme/115189367452185':
            raise ValueError('Minecraft identity mismatch')
        local = layout.ref(mc, 'double')
        holder = layout.ref(mc, '$rm$refs$f7d2ee46')
        world = layout.ref(holder, '$r$f5e94089')
        renderer = layout.ref(holder, '$r$5f3e61eb')
        bounds = layout.ref(layout.ref(local, '$rm$refs$b1199f0c'), '$r$51204d8b')
        print('MC', hex(mc), 'local', hex(local), 'world', hex(world), 'renderer', hex(renderer))
        print('AABB', layout.bounds(bounds))
        for field in layout.fields(layout.name(world)):
            if field['type'] == 'Ljava/util/List;' and not field['access'] & 8:
                try:
                    value = layout.ref(world, field['name'])
                    objects = layout.array_list(value)
                    print('LIST', field['name'], hex(field['offset']), len(objects), [(hex(o), layout.name(o)) for o in objects[:4]])
                except ValueError:
                    pass
        for field in layout.fields(layout.name(renderer)):
            if field['name'].startswith('$rm$number$') and field['type'] == 'J':
                raw = layout.number(renderer + field['offset'], '<Q')
                possible = []
                for rotation in range(1, 64):
                    bits = (raw >> rotation) | ((raw << (64 - rotation)) & ((1 << 64) - 1))
                    value = struct.unpack('<d', struct.pack('<Q', bits))[0]
                    if .01 < abs(value) < 100000:
                        possible.append((rotation, value))
                print('ORIGIN', field['name'], possible)
    finally:
        layout.memory.close()


if __name__ == '__main__':
    main()
