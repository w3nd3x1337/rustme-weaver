import json
from pathlib import Path
from current_layout import Layout

session = json.loads((Path(__file__).resolve().parents[2] / 'bin/FreeCum/Release/session.json').read_text(encoding='utf-8-sig'))
l = Layout(session['sourceDump'])

def text(obj):
    if l.name(obj) != 'java/lang/String':
        return '?'
    coder = l.number(obj + 16, '<B')
    data = l.number(obj + 20) << 3
    count = l.number(data + 12)
    if coder > 1 or count > 2048:
        return '?'
    return l.memory.read(data + 16, count).decode('utf-16-le' if coder else 'latin1') if count else ''

def seq(obj):
    name = l.name(obj)
    if name == 'java/util/ArrayList':
        return l.array_list(obj)
    if name == 'rustme/31123303880200':
        return seq(l.ref(obj, 'abstract'))
    if name == 'java/util/Arrays$ArrayList':
        array = l.ref(obj, 'a')
        size = l.number(array + 12)
        if size > 256:
            raise ValueError('Too many slots')
        return [l.number(array + 16 + i * 4) << 3 for i in range(size)]
    raise ValueError(name)

def refs(obj):
    for f in l.fields(l.name(obj)):
        if not f['access'] & 8 and f['type'].startswith('L'):
            try:
                value = l.number(obj + f['offset']) << 3
                if value:
                    yield f['name'], value
            except ValueError:
                pass

def compound(stack):
    for name, value in refs(stack):
        if l.name(value) == 'rustme/7428347748589':
            return value
        if name.startswith('$rm$refs$'):
            for _, child in refs(value):
                if l.name(child) == 'rustme/7428347748589':
                    return child
    return 0

def tags(stack):
    c = compound(stack)
    if not c:
        return []
    table = l.ref(c, 'boolean')
    keys, values = l.ref(table, 'key'), l.ref(table, 'value')
    size = l.number(keys + 12)
    if size != l.number(values + 12) or size > 8192:
        raise ValueError('Invalid tag table')
    result = []
    for i in range(size):
        key = l.number(keys + 16 + 4 * i) << 3
        value = l.number(values + 16 + 4 * i) << 3
        if key and value:
            name = text(key)
            if name == 'element_name':
                strings = [(n, text(v)) for n, v in refs(value) if l.name(v) == 'java/lang/String']
                result.append((name, strings))
    return result

try:
    root = l.classes['rustme/33226903832']
    mirror = l.memory.q(l.memory.q(root + 0x70))
    f = next(f for f in l.schemas['rustme/33226903832']['fields'] if f['name'] == 'else')
    mc = l.ref(l.number(mirror + f['offset']) << 3, 'implements')
    local = l.ref(mc, 'double')
    world = l.ref(l.ref(mc, '$rm$refs$f7d2ee46'), '$r$f5e94089')
    for player in l.array_list(l.ref(world, 'native')):
        if player == local:
            continue
        print('ENEMY', hex(player), l.name(player))
        try:
            owner=l.ref(player,'$rm$refs$7330a31')
            selected=l.ref(owner,'$r$a942e25e')
            identity=tags(selected) if selected else []
            if l.ref(owner,'$r$a942e25e')!=selected:
                raise ValueError('Held item changed during read')
            print(' SELECTED',hex(selected),identity)
        except ValueError as e:
            print(' SELECTED unavailable',str(e))
        for field in ('class', 'assert'):
            try:
                items = seq(l.ref(player, field))
                print(' EQUIPMENT', field, len(items), [(l.name(o), tags(o)) for o in items])
            except ValueError as e:
                print(' UNAVAILABLE', field, str(e))
finally:
    l.memory.close()
