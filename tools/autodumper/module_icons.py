"""Read live item atlas entries, including the boxed UV representation."""
import collections
import itertools
import math
import re
import struct
import json
from pathlib import Path
from native_profile import field,string
from boxed_profile import numeric_fields


def map_items(graph,obj):
    def ref(value,key):return graph.number(value+field(graph,graph.name(value),key)['offset'])<<3
    table=ref(obj,'table')
    if not table:return
    count=graph.number(table+12)
    if count>131072:raise ValueError('oversize icon cache')
    for i in range(count):
        node=graph.number(table+16+i*4)<<3
        for _ in range(64):
            if not node:break
            yield ref(node,'key'),ref(node,'val' if graph.name(node)=='java/util/concurrent/ConcurrentHashMap$Node' else 'value')
            node=ref(node,'next')


def objects(graph,start,depth=5,limit=300):
    queue=collections.deque([(start,0)]);seen=set()
    while queue and len(seen)<limit:
        obj,level=queue.popleft()
        if obj in seen:continue
        seen.add(obj);yield obj
        if level>=depth:continue
        for _,value,name in graph.references(obj):
            if name.startswith(('rustme/','ru/rustme/','java/util/','kotlin/')):queue.append((value,level+1))


def floating(value,rotation):
    bits=((value>>rotation)|(value<<((32-rotation)&31)))&0xffffffff
    return struct.unpack('<f',struct.pack('<I',bits))[0]


def sprite_numbers(graph,obj):
    fields=[f for f in graph.fields(graph.name(obj)) if not f['access']&8]
    floats=[f for f in fields if f['type']=='F'];integers=[f for f in fields if f['type']=='I']
    if len(floats)==4 and len(integers)==1:
        return [dict(field=f,type='java/lang/Integer',value=graph.number(obj+f['offset'],'<I'),primitive=True) for f in floats]+[
            dict(field=integers[0],type='java/lang/Long',value=graph.number(obj+integers[0]['offset'],'<I'),primitive=True)]
    return numeric_fields(graph,obj)


def reference_pairs(rows,rotations,pairs,reference):
    """Prove the UV axes against known item regions, independently of field names."""
    valid=[]
    for option in (pairs,list(reversed(pairs))):
        checked=0
        for identifier,_,nums in rows:
            if identifier not in reference:continue
            values={n['field']['offset']:n for n in nums};uv=[sorted(floating(values[off]['value'],rotations[off][0]) for off in pair) for pair in option]
            flat=[uv[0][0],uv[1][0],uv[0][1],uv[1][1]]
            if any(abs(a-b)>1e-7 for a,b in zip(flat,reference[identifier])):break
            checked+=1
        else:
            if checked>=16:valid.append(option)
    return valid[0] if len(valid)==1 else None


def uv_layout(samples):
    offsets=[n['field']['offset'] for n in samples[0] if n['type'].endswith('Integer')]
    if len(offsets)!=4:return None
    result={}
    for offset in offsets:
        raw=[next(n['value'] for n in sample if n['field']['offset']==offset) for sample in samples]
        candidates=[]
        for rotation in range(32):
            values=[floating(v,rotation) for v in raw]
            if all(math.isfinite(v) and 0<=v<=1 and abs(v*8192-round(v*8192))<1e-4 for v in values) and max(values)>.02:
                candidates.append((rotation,values))
        if len(candidates)!=1:return None
        result[offset]=candidates[0]
    partitions=[]
    first=offsets[0]
    for other in offsets[1:]:
        rest=[offset for offset in offsets if offset not in (first,other)]
        pairs=[(first,other),tuple(rest)]
        if all(all(0<abs(a-b)<=.5 for a,b in zip(result[x][1],result[y][1])) and max(abs(a-b) for a,b in zip(result[x][1],result[y][1]))-min(abs(a-b) for a,b in zip(result[x][1],result[y][1]))<1e-6 for x,y in pairs):partitions.append(pairs)
    if len(partitions)!=1:return None
    return result,sorted(partitions[0],key=lambda pair:min(pair))


def export(graph,config,output):
    caches=[];seen=set()
    for owner in graph.classes:
        if not owner.startswith('ru/rustme/ui/icon/cache/') or '$' in owner:continue
        for _,lane,_ in graph.references(graph.mirror(owner),True,owner):
            for obj in objects(graph,lane):
                if obj in seen:continue
                seen.add(obj)
                if not graph.inherits(graph.name(obj),'java/util/HashMap'):continue
                rows=[]
                for key,value in map_items(graph,obj):
                    if graph.name(key)!='java/lang/String' or not value:continue
                    identifier=string(graph,key)
                    if not re.fullmatch(r'[a-z0-9_]{1,64}',identifier):continue
                    nums=sprite_numbers(graph,value)
                    if len(nums)==5 and sum(n['type'].endswith('Integer') for n in nums)==4 and sum(n['type'].endswith('Long') for n in nums)==1:rows.append((identifier,graph.name(value),nums))
                if len(rows)>=16:caches.append(rows)
    if not caches:return {'status':'unavailable','reason':'live item icon cache not found'}
    rows=max(caches,key=len);layout=uv_layout([row[2] for row in rows[:32]])
    if layout is None:return {'status':'unavailable','reason':'UV codec is ambiguous'}
    rotations,pairs=layout
    profiles=json.loads((Path(__file__).with_name('reference')/'icon-layouts.json').read_text(encoding='utf-8'))
    profile=profiles.get(rows[0][1])
    if not profile and all(n.get('primitive') for n in rows[0][2]):
        reference=json.loads((Path(__file__).with_name('reference')/'icon-regions.json').read_text(encoding='utf-8'))
        proven=reference_pairs(rows,rotations,pairs,reference)
        if proven:
            names={n['field']['offset']:n['field']['name'] for n in rows[0][2]}
            profile=dict(uFields=[names[off] for off in proven[0]],vFields=[names[off] for off in proven[1]],
                         atlasField=next(n['field']['name'] for n in rows[0][2] if n['type'].endswith('Long')),atlasRotation=0)
    if not profile:return {'status':'unavailable','reason':'atlas integer/axis semantics require validation for this sprite class'}
    offsets={n['field']['name']:n['field']['offset'] for n in rows[0][2]}
    try:pairs=[tuple(offsets[name] for name in profile['uFields']),tuple(offsets[name] for name in profile['vFields'])]
    except KeyError:return {'status':'unavailable','reason':'atlas coordinate fields changed'}
    lines=[f"WEAVER_ICONS 2 {config['processId']} {config['processStartUtcTicks']}"]
    for identifier,_,nums in sorted(rows):
        values={n['field']['offset']:n for n in nums}
        atlas=next(n['value'] for n in nums if n['field']['name']==profile['atlasField'])
        rotation=profile['atlasRotation'];atlas=((atlas>>rotation)|(atlas<<((64-rotation)&63)))&((1<<64)-1)
        if not 0<atlas<100000:continue
        uv=[]
        for pair in pairs:uv.append(sorted(floating(values[off]['value'],rotations[off][0]) for off in pair))
        if not all(0<=v<=1 for pair in uv for v in pair) or any(not 0<pair[1]-pair[0]<=.5 for pair in uv):continue
        lines.append(f'{identifier} {atlas} {uv[0][0]:.9f} {uv[1][0]:.9f} {uv[0][1]:.9f} {uv[1][1]:.9f}')
    if len(lines)<=1:return {'status':'unavailable','reason':'no valid atlas regions'}
    output.write_text('\n'.join(lines)+'\n',encoding='utf-8')
    return {'status':'bound','icons':len(lines)-1,'spriteClass':rows[0][1],'atlasRotation':profile['atlasRotation'],'uvPairs':pairs,'rotations':{str(k):v[0] for k,v in rotations.items()}}
