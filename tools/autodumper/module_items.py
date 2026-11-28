"""Bind item NBT and weapon materials using live semantic values."""
import re
import time
import collections
from native_profile import fast_map, string, path_string


def identifier(graph, mapping):
    for key, tag in fast_map(graph, mapping):
        if graph.name(key) != 'java/lang/String' or string(graph, key) != 'element_name':
            continue
        matches = [(obj, steps, string(graph, obj)) for obj, steps in graph.paths(tag, 'java/lang/String', 3, 100)]
        matches = [row for row in matches if re.fullmatch(r'[a-z0-9_]{1,64}', row[2])]
        if len(matches) == 1:
            return tag, matches[0][1], matches[0][2]
    return None


def held_item(graph, config, local):
    matches = []
    roots=[]
    for first,stack,name in graph.references(local):
        roots.append(([first],stack,name))
        if name.startswith('rustme/'):
            roots.extend(([first,second],value,typ) for second,value,typ in graph.references(stack) if typ.startswith('rustme/'))
    for root_path, stack, name in roots:
        fields = list(graph.fields(name))
        if not name.startswith('rustme/') or not (any(f['type'] == 'I' and not f['access'] & 8 for f in fields) or any(typ=='java/lang/Integer' for _,_,typ in graph.references(stack))):
            continue
        for mapping, steps in graph.paths(stack, 'it/unimi/dsi/fastutil/objects/Object2ObjectOpenHashMap', 5, 350):
            try:
                found = identifier(graph, mapping)
                if found:
                    tag, tag_steps, text = found
                    matches.append((root_path, stack, name, steps, tag, tag_steps, text))
            except (ValueError, OSError, KeyError):
                continue
    synthetic = [row for row in matches if any(step['access'] & 0x1000 for step in row[0])]
    if synthetic:
        matches = synthetic
    identities={(row[1],row[6]) for row in matches}
    if len(identities) != 1:
        return {'status': 'unavailable', 'reason': 'active item is empty or ambiguous', 'candidates': len(matches)}
    root_path, stack, name, steps, tag, tag_steps, text = min(matches,key=lambda row:len(row[0]))
    config.update(itemStackKlass=hex(graph.classes[name]),
                  nbtStringKlass=hex(graph.classes[graph.name(tag)]),
                  nbtMapKlass=hex(graph.classes['it/unimi/dsi/fastutil/objects/Object2ObjectOpenHashMap']),
                  autoHeldItemPath=path_string(graph, local, root_path),
                  autoItemMapPath=path_string(graph, stack, steps),
                  autoItemTagStringPath=path_string(graph, tag, tag_steps),
                  autoActiveItemIdentifier=text)
    stack_roots(graph, config)
    return {'status': 'bound', 'identifier': text, 'stackClass': name}


def stack_roots(graph, config):
    """Follow instance NBT/cached components, excluding the shared item definition."""
    klass = int(config.get('itemStackKlass', '0x0'), 0)
    name = next((name for name, value in graph.classes.items() if value == klass), None)
    if not name:
        return
    fields = [f for f in graph.fields(name) if not f['access'] & 8 and f['type'].startswith('L')]
    for key, predicate in [('autoItemMutableRoots', lambda f: not f['access'] & 16),
                           ('autoItemComponentRoots', lambda f: bool(f['access'] & 0x1000))]:
        config[key] = ','.join(str(f['offset']) for f in fields if predicate(f))


def held_from_players(graph,config,players,entity_class):
    """An empty local hand must not erase the shared player-item field route."""
    allowed={f['offset'] for f in graph.fields(entity_class) if not f['access']&8}
    matches=[]
    for player in players[:8]:
        candidate={}
        try:
            result=held_item(graph,candidate,player)
            path=candidate.get('autoHeldItemPath','')
            if result['status']=='bound' and path and int(path.split(',')[0]) in allowed:matches.append(candidate)
        except (ValueError,OSError,KeyError):continue
    routes={(c['autoHeldItemPath'],c['itemStackKlass']) for c in matches}
    if len(routes)!=1:return {'status':'unavailable','reason':'no unique shared held-item route','candidates':len(routes)}
    candidate=matches[0];candidate.pop('autoActiveItemIdentifier',None)
    config.update(candidate)
    return {'status':'bound','source':'shared player fields; local hand empty','samples':len(matches)}


def local_item(graph,config,mc,local,world):
    stack_type=int(config.get('itemStackKlass','0x0'),0)
    if not stack_type:return {'status':'unavailable','reason':'item stack schema not bound'}
    queue=collections.deque([(mc,[])]);seen={local,world};matches=[]
    while queue and len(seen)<2500:
        obj,path=queue.popleft()
        if obj in seen:continue
        seen.add(obj)
        if graph.classes.get(graph.name(obj))==stack_type:
            for mapping,steps in graph.paths(obj,'it/unimi/dsi/fastutil/objects/Object2ObjectOpenHashMap',5,350):
                found=identifier(graph,mapping)
                if found:matches.append((obj,path,mapping,steps,found))
            continue
        if len(path)>=6:continue
        for f,child,typ in graph.references(obj):
            if typ.startswith(('rustme/','ru/rustme/')):queue.append((child,path+[f]))
    identities={(row[0],row[4][2]) for row in matches}
    if len(identities)!=1:return {'status':'unavailable','reason':'local render item empty or ambiguous','candidates':len(identities)}
    stack,path,mapping,steps,(tag,tag_steps,text)=min(matches,key=lambda row:len(row[1]))
    config.update(autoLocalHeldItemPath=path_string(graph,mc,path),autoLocalItemMapPath=path_string(graph,stack,steps),
                  autoLocalItemTagStringPath=path_string(graph,tag,tag_steps),localItemTagKlass=hex(graph.classes[graph.name(tag)]),
                  autoActiveItemIdentifier=text)
    return {'status':'bound','identifier':text,'proof':'unique local render stack; element_name NBT and string-tag identity'}


def skin_materials(graph, config, timeout=12):
    weapon = config.get('autoActiveItemIdentifier')
    if not weapon:
        return {'status': 'unavailable', 'reason': 'hold a weapon in the loaded world'}
    expected = weapon + '/default'
    deadline = time.monotonic() + timeout
    matches = []
    for name, schema in graph.schemas.items():
        if time.monotonic() > deadline:
            break
        if not name.startswith('rustme/') or '$$Lambda' in name or not any(f['access'] & 8 and f['type'].startswith('L') for f in schema['fields']):
            continue
        try:
            for root_field, cache, kind in graph.references(graph.mirror(name), True, name):
                if kind not in ('java/util/HashMap', 'java/util/LinkedHashMap'):
                    continue
                for inner in graph.map_values(cache):
                    nested=graph.name(inner) in ('java/util/HashMap','java/util/LinkedHashMap')
                    for model in graph.map_values(inner) if nested else [inner]:
                        refs = list(graph.references(model))
                        names = [f for f, obj, typ in refs if typ == 'java/lang/String' and string(graph, obj) == expected]
                        arrays = []
                        for f, obj, typ in refs:
                            if typ != '[I':
                                continue
                            count = graph.number(obj + 12)
                            ids=[graph.number(obj+16+i*4) for i in range(count)] if 0<count<=16 else []
                            if ids and any(ids) and all(0 <= value < 0x1000000 for value in ids):
                                arrays.append(f)
                        if names and len(arrays) == 1:
                            matches.append((name, root_field, graph.name(model), names[0], arrays[0], model,2 if nested else 1))
        except (ValueError, OSError, KeyError):
            continue
    unique = {row[5] for row in matches}
    if len(unique) != 1:
        return {'status': 'unavailable', 'reason': 'weapon model cache is empty or ambiguous', 'candidates': len(unique)}
    owner, root_field, model, name_field, array_field, _, depth = matches[0]
    config.update(skinLoaderKlass=hex(graph.classes[owner]), skinModelKlass=hex(graph.classes[model]),
                  autoSkinCacheField=root_field['offset'], autoSkinNameField=name_field['offset'],
                  autoSkinTexturesField=array_field['offset'],autoSkinCacheDepth=depth)
    return {'status': 'bound', 'weapon': weapon, 'modelClass': model}
