"""Bind confirmed-hit UI clocks through a unique listener instance."""
import collections
import itertools
import time
from native_profile import path_string
from boxed_profile import numeric_fields


def clock_fields(graph,obj):
    result=[n for n in numeric_fields(graph,obj) if n['type'].endswith('Long')]
    result.extend(dict(field=f,type='J',value=graph.number(obj+f['offset'],'<Q'))
                  for f in graph.fields(graph.name(obj)) if f['type']=='J' and not f['access']&8)
    return result


def bind(graph,config,mc,local,world):
    if config.get('autoHitMarkerPath') and config.get('autoHitBeginField') and config.get('autoHitEndField'):
        try:
            obj=mc
            for row in config['autoHitMarkerPath'].split(';'):
                offset,expected=map(int,row.split(','))
                if offset==0xffff1:
                    values={value for value in graph.array_list(obj) if graph.number(value+8)<<3==expected}
                    if len(values)!=1:raise ValueError('ambiguous hit listener')
                    obj=values.pop()
                else:obj=graph.number(obj+offset)<<3
                if graph.number(obj+8)<<3!=expected:raise ValueError('hit path changed')
            nums={n['field']['offset']:n for n in clock_fields(graph,obj)}
            a=nums[config['autoHitBeginField']]['value'];b=nums[config['autoHitEndField']]['value']
            if config.get('autoHitClockUnordered'):a,b=sorted((a,b))
            if 0<=a<=b and b-a<=2_000_000_000:return {'status':'bound','sourceClass':graph.name(obj),'durationNs':b-a,'reused':True}
        except (ValueError,OSError,KeyError):pass
    from signature_index import resolve
    signature=resolve(graph,'hit-feedback')
    if signature.get('status','matched')!='matched':return {'status':'unavailable','reason':'hit packet semantic signature is not loaded or has changed'}
    targets=set(signature.get('owners',[]))
    queue=collections.deque([(mc,[])]);seen=set();matches=[];empty=[];now=time.perf_counter_ns()
    while queue and len(seen)<16000:
        obj,path=queue.popleft()
        if obj in seen or obj in (local,world):continue
        seen.add(obj);name=graph.name(obj)
        if name in targets:
            longs=clock_fields(graph,obj)
            if len(longs)==2 and all(n['value']==0 for n in longs):empty.append((obj,path,tuple(longs)))
            clocks=[n for n in longs if 0<n['value']<=now+2_000_000_000 and now-n['value']<3_600_000_000_000]
            pairs=[(a,b) for a,b in itertools.permutations(clocks,2) if 0<b['value']-a['value']<=2_000_000_000]
            if len(pairs)==1:matches.append((obj,path,pairs[0]))
        if len(path)>=9:continue
        if name=='java/util/ArrayList':
            for child in graph.array_list(obj):
                typ=graph.name(child)
                if typ.startswith(('rustme/','ru/rustme/')):queue.append((child,path+[dict(kind='list-value',offset=0xffff1,object=child,owner=name)]))
            continue
        for f,child,typ in graph.references(obj):
            if typ.startswith(('rustme/','ru/rustme/')) or typ=='java/util/ArrayList':queue.append((child,path+[f]))
    unordered=False
    if not matches and len(empty)==1:matches=empty;unordered=True
    if len(matches)!=1:return {'status':'unavailable','reason':'confirmed hit clock pair is empty or ambiguous','candidates':len(matches)}
    obj,path,(begin,end)=matches[0]
    if begin['type']!=end['type']:return {'status':'unavailable','reason':'mixed hit clock storage'}
    config.update(hitMarkerKlass=hex(graph.classes[graph.name(obj)]),autoHitMarkerPath=path_string(graph,mc,path),
                  autoHitClockUnordered=int(unordered),
                  autoHitMarkerObject='0x0',autoHitBeginField=begin['field']['offset'],autoHitEndField=end['field']['offset'],
                  autoHitDecoders='' if begin['type']=='J' else f"{begin['field']['offset']},0,0,64;{end['field']['offset']},0,0,64")
    return {'status':'bound','sourceClass':graph.name(obj),'durationNs':end['value']-begin['value']}
