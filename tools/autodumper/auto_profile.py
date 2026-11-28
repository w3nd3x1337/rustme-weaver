import collections
import json
import math
from pathlib import Path
import re
import struct
import sys

BINDING = Path(__file__).resolve().parent.parent / 'binding'
sys.path.insert(0, str(BINDING))


def normalized_type(descriptor):
    return re.sub(r'Lrustme/[^;]+;', 'L<obfuscated>;', descriptor)


def shape(entry):
    return collections.Counter((normalized_type(field['type']), field['access'] & ~0x1000)
                               for field in entry['fields'] if not field['access'] & 0x1000)


def similarity(left, right):
    total = sum(left.values()) + sum(right.values())
    return 2 * sum((left & right).values()) / total if total else 0


def rank_roles(previous, current, session):
    old = {int(entry['klass'], 16): entry for entry in previous}
    candidates = [(entry, shape(entry)) for entry in current if entry['name'].startswith('rustme/')]
    named = {entry['name']: entry for entry in current}
    result = {}
    for key, address in session.items():
        if not key.endswith('Klass'):
            continue
        try:
            original = old.get(int(str(address), 0))
        except ValueError:
            continue
        if not original:
            continue
        expected = shape(original)
        if original['name'] in named:
            rows = [(1., named[original['name']], 'same-name')]
        else:
            rows = sorted(((similarity(expected, fingerprint), entry, 'structure') for entry, fingerprint in candidates),
                          key=lambda row: (-row[0], row[1]['name']))[:5]
        result[key] = {'previousClass': original['name'], 'candidates': [
            {'name': entry['name'], 'score': score, 'evidence': reason} for score, entry, reason in rows],
                       'status': 'unverified'}
    return result


def confident_candidate(role, minimum=.90, margin=.10):
    rows = role.get('candidates', [])
    if not rows or rows[0]['score'] < minimum:
        return None
    if len(rows) > 1 and rows[0]['score'] - rows[1]['score'] < margin:
        return None
    return rows[0]['name']


def scalar_codec(field):
    descriptor = field['type']
    formats = {'D': '<d', 'F': '<f', 'J': '<q', 'I': '<i', 'Z': '<B', 'B': '<b', 'S': '<h', 'C': '<H'}
    if descriptor in formats:
        return {'storage': 'jvm-primitive', 'format': formats[descriptor], 'semanticDecoder': 'unverified'}
    if descriptor in ('Ljava/lang/Integer;', 'Ljava/lang/Long;'):
        return {'storage': 'boxed', 'valueOffset': 12 if 'Integer' in descriptor else 16,
                'format': '<I' if 'Integer' in descriptor else '<Q', 'semanticDecoder': 'unverified'}
    return {'storage': 'reference', 'semanticDecoder': 'unverified'}


class LiveGraph:
    def __init__(self, snapshot, cache):
        from schema_index import Memory
        if (snapshot['processId'], str(snapshot['processStartUtcTicks'])) != (cache['processId'], str(cache['processStartUtcTicks'])):
            raise ValueError('Snapshot and class cache belong to different process instances')
        self.snapshot = snapshot
        self.cache = cache
        self.classes = dict(zip(cache['names'], (int(address, 16) for address in cache['addresses'])))
        self.names = {address: name for name, address in self.classes.items()}
        self.schemas = {entry['name']: entry for entry in snapshot['classes']}
        for entry in snapshot['classes']:
            if self.classes.get(entry['name']) != int(entry['klass'], 16):
                raise ValueError('Class address changed since capture: ' + entry['name'])
        self.memory = Memory(cache['processId'])
        try:
            self.memory.validate_start(cache['processStartUtcTicks'])
        except BaseException:
            self.memory.close()
            raise
        self.mirror_offset = 0xf8 if self.memory.pool_offset == 0x128 else 0x70
        self.name_slot = None
        try:
            candidates = None
            for anchor in ('java/lang/Object','java/util/ArrayList','java/lang/String'):
                found = set()
                klass = self.classes.get(anchor)
                if not klass:
                    continue
                data = self.memory.read(klass, 0x128)
                for offset in range(0, len(data)-7, 8):
                    pointer = struct.unpack_from('<Q',data,offset)[0]
                    try:
                        size=self.number(pointer+4,'<H')
                        if size==len(anchor) and self.memory.read(pointer+6,size).decode('ascii')==anchor:
                            found.add(offset)
                    except (OSError,ValueError,UnicodeError):
                        pass
                candidates = found if candidates is None else candidates & found
            if candidates and len(candidates)==1:
                self.name_slot = candidates.pop()
            self.learn_primitive_arrays()
        except BaseException:
            self.memory.close()
            raise

    def learn_primitive_arrays(self):
        learned=set()
        for name,schema in self.schemas.items():
            fields=[f for f in schema['fields'] if f['access']&8 and f['type'] in ('[I','[F','[D','[J','[B','[S','[C','[Z') and f['type'] not in learned]
            if not fields:continue
            try:
                mirror=self.mirror(name)
                for field in fields:
                    obj=self.number(mirror+field['offset'])<<3
                    if not obj:continue
                    klass=self.number(obj+8)<<3
                    self.names[klass]=field['type'];learned.add(field['type'])
            except (OSError,ValueError):continue

    def number(self, address, fmt='<I'):
        return struct.unpack(fmt, self.memory.read(address, struct.calcsize(fmt)))[0]

    def name(self, obj):
        if not obj:
            return ''
        klass=self.number(obj+8)<<3
        name=self.names.get(klass)
        if name is not None:
            return name
        if self.name_slot is not None:
            try:
                pointer=self.memory.q(klass+self.name_slot)
                size=self.number(pointer+4,'<H')
                if 0<size<512:
                    descriptor=self.memory.read(pointer+6,size).decode('utf-8')
                    if re.fullmatch(r'\[+(?:[BCDFIJSZ]|L[^.;\[\x00]+;)',descriptor):
                        self.names[klass]=descriptor
                        return descriptor
            except (OSError,ValueError,UnicodeError):
                pass
        return ''

    def elements(self,obj):
        name=self.name(obj)
        if not name.startswith(('[L','[[')):
            return []
        count=self.number(obj+12)
        if count>8192:
            raise ValueError('Object array is too large for semantic inspection')
        return [value<<3 for value in struct.unpack('<'+str(count)+'I',self.memory.read(obj+16,count*4))] if count else []

    def mirror(self, name):
        klass = self.classes[name]
        mirror = self.memory.q(self.memory.q(klass + self.mirror_offset))
        if self.memory.q(mirror + 16) != klass:
            raise ValueError('Class mirror identity mismatch: ' + name)
        return mirror

    def fields(self, name):
        visited = set()
        while name and name not in visited and len(visited) < 32:
            visited.add(name)
            entry = self.schemas.get(name)
            if not entry:
                break
            yield from entry['fields']
            name = self.names.get(int(entry['superKlass'], 16))

    def inherits(self, name, base):
        visited = set()
        while name and name not in visited and len(visited) < 32:
            if name == base:
                return True
            visited.add(name)
            entry = self.schemas.get(name)
            name = self.names.get(int(entry['superKlass'], 16)) if entry else None
        return False

    def references(self, obj, static=False, owner=None):
        name = owner if static else self.name(obj)
        for field in self.fields(name):
            if bool(field['access'] & 8) != static or not field['type'].startswith(('L', '[')):
                continue
            try:
                value = self.number(obj + field['offset']) << 3
                target = self.name(value)
                if value and not target and field['type'].startswith('['):
                    # The field's JVM descriptor proves primitive/reference array storage.
                    # ArrayKlass has no ConstantPool and is absent from the InstanceKlass cache.
                    target = field['type']
                    self.names[self.number(value+8)<<3] = target
                if value and target:
                    yield field, value, target
            except (OSError, ValueError, struct.error):
                continue

    def paths(self, obj, target, depth=2, limit=500):
        queue = collections.deque([(obj, [])])
        visited = set()
        matches = []
        while queue and len(visited) < limit:
            value, path = queue.popleft()
            if value in visited:
                continue
            visited.add(value)
            if self.name(value) == target:
                matches.append((value, path))
                continue
            if len(path) >= depth:
                continue
            name=self.name(value)
            if name in ('java/util/HashMap','java/util/LinkedHashMap','java/util/concurrent/ConcurrentHashMap','it/unimi/dsi/fastutil/objects/Object2ObjectOpenHashMap'):
                for child in self.map_values(value):
                    queue.append((child,path+[dict(kind='map-value',offset=0xffff0,object=child,owner=name)]))
            for field, child, name in self.references(value):
                if name.startswith(('rustme/','ru/rustme/')) or name==target or name in ('java/util/HashMap','java/util/LinkedHashMap','java/util/concurrent/ConcurrentHashMap','java/util/Collections$SynchronizedMap','java/util/Collections$UnmodifiableMap','it/unimi/dsi/fastutil/objects/Object2ObjectOpenHashMap','kotlin/SynchronizedLazyImpl','kotlin/UnsafeLazyImpl','kotlin/SafePublicationLazyImpl','java/util/concurrent/atomic/AtomicReference','java/util/Optional','java/lang/ref/WeakReference','java/lang/ref/SoftReference'):
                    queue.append((child, path + [dict(field, owner=self.name(value))]))
        return matches

    def map_values(self,obj):
        def ref(obj,key):
            f=next(f for f in self.fields(self.name(obj)) if f['name']==key and not f['access']&8)
            return self.number(obj+f['offset'])<<3
        try:
            if self.name(obj)=='it/unimi/dsi/fastutil/objects/Object2ObjectOpenHashMap':
                array=ref(obj,'value');count=self.number(array+12)
                if count>8192:return []
                return [v for i in range(count) if (v:=self.number(array+16+i*4)<<3)]
            table=ref(obj,'table')
            if not table:return []
            count=self.number(table+12)
            if count>8192:return []
            result=[]
            for i in range(count):
                node=self.number(table+16+i*4)<<3;seen=set()
                while node and node not in seen and len(seen)<64:
                    seen.add(node);child=ref(node,'val' if self.name(obj)=='java/util/concurrent/ConcurrentHashMap' else 'value')
                    if child:result.append(child)
                    node=ref(node,'next')
            return result
        except (ValueError,OSError,StopIteration):return []

    def array_list(self, obj):
        if self.name(obj) != 'java/util/ArrayList':
            raise ValueError('Not ArrayList')
        fields = {field['name']: field for field in self.fields('java/util/ArrayList')}
        size = self.number(obj + fields['size']['offset'])
        data = self.number(obj + fields['elementData']['offset']) << 3
        capacity = self.number(data + 12)
        if size > 8192 or size > capacity:
            raise ValueError('Invalid ArrayList bounds')
        return [self.number(data + 16 + index * 4) << 3 for index in range(size)]


def discover(snapshot, cache, previous, session):
    roles = rank_roles(previous, snapshot['classes'], session)
    reference=Path(__file__).with_name('reference')/'roles.json'
    if reference.exists():
        baseline=json.loads(reference.read_text(encoding='utf-8-sig'))
        for role,value in rank_roles(baseline['classes'],snapshot['classes'],baseline['session']).items():
            existing=roles.get(role,{}).get('candidates',[])
            incoming=value.get('candidates',[])
            if not existing or incoming and incoming[0]['score']>existing[0]['score']:
                roles[role]=value
    result = {'processId': snapshot['processId'], 'processStartUtcTicks': snapshot['processStartUtcTicks'],
              'status': 'analysis-incomplete', 'runtimeReady': False, 'roles': roles,
              'decoders': {}, 'missing': [], 'sourcePublicationAllowed': False}
    graph = LiveGraph(snapshot, cache)
    confirmed = {}

    def accept(role, name, proof, obj=None, path=None):
        roles.setdefault(role, {})
        roles[role].update(status='live-validated', resolvedClass=name, proof=proof)
        if obj:
            roles[role]['object'] = hex(obj)
        if path is not None:
            roles[role]['path'] = path
        confirmed[role] = name

    try:
        for role, info in roles.items():
            name = info['previousClass']
            if name in graph.classes and not name.startswith('rustme/'):
                accept(role, name, 'Unobfuscated JVM name and live class mirror')
                graph.mirror(name)
        root = confident_candidate(roles.get('layoutRootKlass', {}), .999, .01)
        owner = confident_candidate(roles.get('layoutRootOwnerKlass', {}))
        minecraft = confident_candidate(roles.get('minecraftKlass', {}))
        clients = []
        if root and owner and minecraft:
            for field, obj, target in graph.references(graph.mirror(root), True, root):
                if target != owner:
                    continue
                for child, mc, target in graph.references(obj):
                    if target == minecraft:
                        clients.append((field, obj, child, mc))
        if len(clients) != 1:
            result['missing'].append('Unique validated root -> owner -> Minecraft chain')
            return result
        field, owner_obj, child, mc = clients[0]
        accept('layoutRootKlass', root, 'Unique live static reference chain', path=[field])
        accept('layoutRootOwnerKlass', owner, 'Static root value has expected runtime class', owner_obj, [child])
        accept('minecraftKlass', minecraft, 'Unique runtime class reached from static root', mc)

        for role in ('renderManagerKlass',):
            target = confident_candidate(roles.get(role, {}), .90, .10)
            if not target:
                continue
            matches = graph.paths(mc, target, 3)
            if len(matches) == 1:
                obj, path = matches[0]
                accept(role, target, 'Unique reference path from validated Minecraft object', obj, path)

        entity = confident_candidate(roles.get('entityBaseKlass', {}))
        locals_found = [(field, obj, name) for field, obj, name in graph.references(mc) if entity and graph.inherits(name, entity)]
        if len(locals_found) == 1:
            field, local, local_name = locals_found[0]
            accept('entityBaseKlass', entity, 'Unique local-player reference inherits this class', local, [field])
            result['localPlayerClass'] = local_name
            result['localPlayerObject'] = hex(local)
            bounds = confident_candidate(roles.get('boundsKlass', {}), .999, .01)
            matches = graph.paths(local, bounds, 2) if bounds else []
            if len(matches) == 1:
                box, path = matches[0]
                fields = [field for field in graph.fields(bounds) if not field['access'] & 8]
                values = [(field, graph.number(box + field['offset'], '<d')) for field in fields if field['type'] == 'D']
                if len(values) == 6 and all(math.isfinite(value) and abs(value) < 1e7 for _, value in values):
                    accept('boundsKlass', bounds, 'Six finite native doubles reached from local player', box, path)
                    result['decoders']['bounds'] = {'storage': 'native-double', 'axisAssignment': 'unverified',
                        'fields': [dict(field, sampledValue=value, codec=scalar_codec(field)) for field, value in values]}

            queue = collections.deque([(local, [])])
            visited = set()
            worlds = []
            while queue and len(visited) < 800:
                obj, path = queue.popleft()
                if obj in visited or obj == mc:
                    continue
                visited.add(obj)
                for field, value, name in graph.references(obj):
                    if name == 'java/util/ArrayList':
                        players = graph.array_list(value)
                        if (local in players and len(players) >= 1
                            and all(not player or graph.inherits(graph.name(player), entity) for player in players)
                            and all(any(name == 'com/mojang/authlib/GameProfile' for _, _, name in graph.references(player)) for player in players if player)):
                            worlds.append((obj, path, field, len(players)))
                    elif name.startswith('rustme/') and len(path) < 3:
                        queue.append((value, path + [dict(field, owner=graph.name(obj))]))
            result['worldCandidates']=[dict(object=hex(obj),type=graph.name(obj),path=path,field=field,count=count) for obj,path,field,count in worlds]
            if len(worlds) == 1:
                obj, path, field, count = worlds[0]
                accept('worldBaseKlass', graph.name(obj), 'World player list contains local player and only entity instances', obj, path)
                result['worldPlayerList'] = dict(field, count=count)

        camera = confident_candidate(roles.get('cameraKlass', {}), .999, .01)
        buffers = {}
        if camera:
            for field, obj, name in graph.references(graph.mirror(camera), True, camera):
                if name not in ('java/nio/DirectFloatBufferU', 'java/nio/DirectFloatBufferS') or graph.number(obj + 32) != 16:
                    continue
                values = struct.unpack('<16f', graph.memory.read(graph.memory.q(obj + 16), 64))
                if not all(math.isfinite(value) for value in values):
                    continue
                if abs(values[11] + 1) < .01 and abs(values[15]) < .01 and values[0] > 0 and values[5] > 0:
                    buffers.setdefault('projection', []).append(dict(field, values=values))
                elif abs(values[15] - 1) < .01:
                    buffers.setdefault('view', []).append(dict(field, values=values))
            if len(buffers.get('projection', [])) == len(buffers.get('view', [])) == 1:
                accept('cameraKlass', camera, 'Unique finite projection and view matrices in direct float buffers')
                result['decoders']['camera'] = {'storage': 'native-float-matrices', 'buffers': buffers}

        graph.memory.validate_start(cache['processStartUtcTicks'])
        for role in roles:
            if role not in confirmed:
                result['missing'].append(role)
        result['missing'].extend(['Semantic field aliases for client modules', 'Coordinate axis and encoded-number semantics'])
        result['validatedRoleCount'] = len(confirmed)
        return result
    finally:
        graph.memory.close()


def main():
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument('--snapshot', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    root = BINDING.parent.parent
    read = lambda path: json.loads(path.read_text(encoding='utf-8-sig'))
    report = discover(read(args.snapshot), read(BINDING/'fielddump-classes.json'),
                      read(root/'src/client/game/generated/classes.json'), read(root/'bin/FreeCum/Release/session.json'))
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
    print(json.dumps({'validatedRoles': [role for role, value in report['roles'].items() if value.get('status')=='live-validated'],
                      'missing': report['missing'], 'runtimeReady': report['runtimeReady']}, ensure_ascii=False))


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    main()
