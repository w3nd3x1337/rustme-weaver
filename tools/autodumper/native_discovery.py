"""Prove native core semantics after runtime class and field shuffling."""
import collections
import itertools
import math
import struct
import time
import json
from pathlib import Path
from auto_profile import LiveGraph
from native_profile import materialize


def chain(schemas,names,name):
    result=[]
    while name in schemas and name not in result and len(result)<32:
        result.append(name);name=names.get(int(schemas[name]['superKlass'],16))
    return result


def gui_roles(snapshot,baseline,base_session,report):
    old={c['name']:c for c in baseline};new={c['name']:c for c in snapshot['classes']}
    old_names={int(c['klass'],16):c['name'] for c in baseline};new_names={int(c['klass'],16):c['name'] for c in snapshot['classes']}
    prefix='ru/rustme/ui/element/screen/inventory/player/'
    leaves=[n for n in old if n.startswith(prefix) and '$' not in n]
    for role in ('guiScreenKlass','guiContainerKlass'):
        previous=old_names.get(int(base_session.get(role,'0x0'),0));matches=set()
        if previous not in old or not any(previous in chain(old,old_names,leaf) for leaf in leaves):
            reference=Path(__file__).with_name('reference')/'roles.json'
            if reference.exists():
                saved=json.loads(reference.read_text(encoding='utf-8-sig'))
                old={c['name']:c for c in saved['classes']};old_names={int(c['klass'],16):c['name'] for c in saved['classes']}
                previous=old_names.get(int(saved['session'].get(role,'0x0'),0))
                leaves=[n for n in old if n.startswith(prefix) and '$' not in n]
        if previous in new:
            report['roles'].setdefault(role,{}).update(status='live-validated',resolvedClass=previous,proof='Stable class name and matching inheritance')
            continue
        for leaf in leaves:
            ancestors=chain(old,old_names,leaf)
            if previous not in ancestors:continue
            depth=ancestors.index(previous)
            for name in new:
                if not name.startswith(prefix) or '$' in name:continue
                current=chain(new,new_names,name)
                if len(current)!=len(ancestors):continue
                if leaf in new and name!=leaf:continue
                matches.add(current[depth])
        if len(matches)!=1:raise ValueError('GUI inheritance role is ambiguous: '+role)
        report['roles'].setdefault(role,{}).update(status='live-validated',resolvedClass=matches.pop(),proof='Inventory semantic class and matching inheritance depth')


def candidates(fields,values):
    result=[]
    for order in itertools.permutations(range(6)):
        widths=[values[order[i+3]]-values[order[i]] for i in range(3)]
        if .2<widths[0]<1.5 and 1<widths[1]<2.5 and .2<widths[2]<1.5:result.append(order)
    return result


def complete_native_roles(graph,report):
    """Validate live geometry/matrices when class-shape ranking changed."""
    from boxed_profile import camera,descendants
    roles=report['roles']
    if roles.get('cameraKlass',{}).get('status')!='live-validated':
        name,_=camera(graph,roles);buffers={}
        for f,obj,typ in graph.references(graph.mirror(name),True,name):
            if typ not in ('java/nio/DirectFloatBufferU','java/nio/DirectFloatBufferS') or graph.number(obj+32)!=16:continue
            values=struct.unpack('<16f',graph.memory.read(graph.memory.q(obj+16),64))
            kind='projection' if abs(values[11]+1)<.01 and abs(values[15])<.01 else 'view' if abs(values[15]-1)<.01 else None
            if kind:buffers.setdefault(kind,[]).append(dict(f,values=values))
        if any(len(buffers.get(key,[]))!=1 for key in ('view','projection')):raise ValueError('Native camera matrix roles are ambiguous')
        roles.setdefault('cameraKlass',{}).update(status='live-validated',resolvedClass=name,proof='Unique live projection/view/viewport buffer holder')
        report['decoders']['camera']=dict(storage='native-float-matrices',buffers=buffers)
    if roles.get('renderManagerKlass',{}).get('status')!='live-validated':
        mc=int(roles['minecraftKlass']['object'],16);local=int(report['localPlayerObject'],16);world=int(roles['worldBaseKlass']['object'],16)
        fields=report['decoders']['bounds']['fields'];values=[f['sampledValue'] for f in fields];orders=candidates(fields,values)
        if len(orders)!=2:raise ValueError('Native player geometry is ambiguous')
        order=orders[0];center=[(values[order[i]]+values[order[i+3]])*.5 for i in range(3)];center[1]=values[order[1]]
        matches=[]
        for obj,path in descendants(graph,mc,(local,world),3,1500):
            raw=[(f,graph.number(obj+f['offset'],'<d')) for f in graph.fields(graph.name(obj)) if f['type']=='D' and not f['access']&8]
            if len(raw)!=6:continue
            groups=[[f for f,v in raw if math.isfinite(v) and abs(v-axis)<8] for axis in center]
            if all(len(group)==2 for group in groups) and len({f['offset'] for group in groups for f in group})==6:matches.append((obj,path))
        if len(matches)!=1:raise ValueError('Native renderer origins are empty or ambiguous ('+str(len(matches))+')')
        obj,path=matches[0];roles.setdefault('renderManagerKlass',{}).update(status='live-validated',resolvedClass=graph.name(obj),object=hex(obj),path=path,proof='Two finite native origin triplets matching local bounds')


def calibrate(graph,report,previous=None,timeout=0):
    local=int(report['localPlayerObject'],16);box=local
    for step in report['roles']['boundsKlass']['path']:box=graph.number(box+step['offset'])<<3
    fields=report['decoders']['bounds']['fields']
    read=lambda:[graph.number(box+f['offset'],'<d') for f in fields]
    initial=read();orders=candidates(fields,initial)
    if len(orders)!=2:raise ValueError('Native bounds do not admit exactly two horizontal assignments')
    camera=graph.mirror(report['roles']['cameraKlass']['resolvedClass'])
    slot=report['decoders']['camera']['buffers']['view'][0]['offset']
    def matrix():
        buf=graph.number(camera+slot)<<3
        return struct.unpack('<16f',graph.memory.read(graph.memory.q(buf+16),64))
    selected=None;proof={}
    if previous:
        before={f['offset']:f['sampledValue'] for f in previous['decoders']['bounds']['fields']}
        before=[before[f['offset']] for f in fields];view=matrix();options=[]
        for order in orders:
            delta=[(initial[order[i]]+initial[order[i+3]]-before[order[i]]-before[order[i+3]])*.5 for i in range(3)]
            eye=[sum(view[k*4+j]*delta[k] for k in range(3)) for j in range(3)]
            if eye[2]<-.2 and abs(eye[2])>abs(eye[0])*.5:options.append((order,eye))
        if len(options)==1:selected=options[0][0];proof={'userForwardDelta':options[0][1]}
    adaptive=False
    if selected is None and timeout<=0:
        # Keep the horizontal basis explicit. The client resolves its orientation
        # against observed OpenGL entity translations instead of guessing X/Z.
        selected=orders[0];adaptive=True;proof={'horizontalBasis':'unoriented','orientationSource':'live-render-translation-votes'}
    if selected is None:
        import ctypes
        user=ctypes.WinDLL('user32');scores=[0.,0.];samples=0;deadline=time.monotonic()+timeout
        print('Проверяю оси по обычному движению WASD в игре...',flush=True)
        before=read()
        while time.monotonic()<deadline:
            time.sleep(.05);now=read();view=matrix()
            forward=bool(user.GetAsyncKeyState(ord('W'))&0x8000)-bool(user.GetAsyncKeyState(ord('S'))&0x8000)
            right=bool(user.GetAsyncKeyState(ord('D'))&0x8000)-bool(user.GetAsyncKeyState(ord('A'))&0x8000)
            if not forward and not right:before=now;continue
            accepted=True;cosines=[]
            for order in orders:
                delta=[(now[order[i]]+now[order[i+3]]-before[order[i]]-before[order[i+3]])*.5 for i in range(3)]
                eye=[sum(view[k*4+j]*delta[k] for k in range(3)) for j in range(3)]
                length=math.hypot(eye[0],eye[2])
                if not .015<length<2:accepted=False;break
                cosines.append((eye[0]*right-eye[2]*forward)/(length*math.hypot(right,forward)))
            if accepted:
                samples+=1;scores=[a+b for a,b in zip(scores,cosines)]
                best=max(range(2),key=lambda i:scores[i]);other=1-best
                if samples>=12 and scores[best]/samples>.75 and (scores[best]-scores[other])/samples>.5:
                    selected=orders[best];proof={'motionSamples':samples,'scores':scores};break
            before=now
        if selected is None:raise ValueError('Оси пока не подтверждены. Пройди вперёд и вбок с открытой игрой и повтори запуск.')
    values=read();ordered=[fields[i] for i in selected]
    assignment='validated-render-adaptive-basis' if adaptive else ('validated-keybinding-motion' if not previous else 'validated-user-forward-calibration')
    report['decoders']['bounds'].update(axisAssignment=assignment,fields=ordered,movementProof=proof)
    renderer=int(report['roles']['renderManagerKlass']['object'],16)
    raw=[dict(f,value=graph.number(renderer+f['offset'],'<d')) for f in graph.fields(graph.name(renderer)) if f['type']=='D' and not f['access']&8]
    center=[(values[selected[i]]+values[selected[i+3]])*.5 for i in range(3)];center[1]=values[selected[1]]
    groups=[sorted([f for f in raw if abs(f['value']-v)<8],key=lambda f:f['offset']) for v in center]
    if any(len(group)!=2 for group in groups):raise ValueError('Camera origins do not match calibrated native bounds')
    report['decoders']['origins']={'fields':[groups[axis][triplet] for triplet in range(2) for axis in range(3)]}


def semantic_graph(graph,report):
    mc=int(report['roles']['minecraftKlass']['object'],16);local=int(report['localPlayerObject'],16)
    world=int(report['roles']['worldBaseKlass']['object'],16)
    queue=collections.deque([(mc,[],0),(local,['local'],0)]);seen=set();rows=[]
    while queue and len(seen)<5000:
        obj,path,depth=queue.popleft()
        if obj in seen or obj==world:continue
        seen.add(obj);name=graph.name(obj);refs=[];numbers=[]
        if name=='java/util/ArrayList' or name.startswith(('[L','[[')):
            try:
                values=graph.array_list(obj) if name=='java/util/ArrayList' else graph.elements(obj)
                for i,v in enumerate(values[:64]):
                    if graph.name(v).startswith(('rustme/','ru/rustme/')) and depth<6:queue.append((v,path+[f'[{i}]'],depth+1))
            except (ValueError,KeyError):pass
        for f,v,t in graph.references(obj):
            refs.append(dict(field=f['name'],offset=f['offset'],object=hex(v),type=t))
            if depth<6 and (t.startswith(('rustme/','ru/rustme/','[L','[[')) or t in ('java/util/ArrayList','java/util/HashMap','java/util/HashMap$Node')):queue.append((v,path+[f['name']],depth+1))
        if name.startswith(('rustme/','ru/rustme/')):
            for f in graph.fields(name):
                if f['access']&8 or f['type'] not in ('D','F','J','I','Z'):continue
                value=graph.number(obj+f['offset'],{'D':'<d','F':'<f','J':'<q','I':'<i','Z':'<B'}[f['type']])
                numbers.append(dict(field=f['name'],offset=f['offset'],type=f['type'],value=value))
        rows.append(dict(type=name,object=hex(obj),path=path,refs=refs,numbers=numbers))
    return rows


def build(snapshot,cache,report,baseline,base_session,previous=None):
    boxed=bool(base_session.get('autoBoundsDecoders')) or bool(snapshot.get('classes')) and not any(sum(f['type']=='D' and not f['access']&8 for f in c['fields'])==6 for c in snapshot['classes'] if c['name'].startswith('rustme/'))
    if boxed and report.get('decoders',{}).get('bounds',{}).get('storage')!='native-double':
        from boxed_profile import materialize as boxed_materialize
        return boxed_materialize(snapshot,cache,report,baseline,base_session)
    if report['roles'].get('worldBaseKlass',{}).get('status')!='live-validated':
        # A boxed runtime has no six native-double fields; prove its live AABB
        # instead of mistaking a different numeric representation for no world.
        raise ValueError('Игровой мир не загружен или его структура не подтверждена. Зайди в мир RustMe и повтори запуск. Старые привязки сохранены.')
    gui_roles(snapshot,baseline,base_session,report)
    graph=LiveGraph(snapshot,cache)
    try:
        if report['roles']['worldBaseKlass'].get('status')!='live-validated':raise ValueError('Игровой мир не загружен: список игроков не подтверждён. Зайди в мир RustMe и повтори запуск.')
        complete_native_roles(graph,report)
        calibrate(graph,report,previous)
        nodes=semantic_graph(graph,report)
    finally:graph.memory.close()
    report['screenPath']=[{'offset':0}]
    return materialize(snapshot,cache,report,nodes,base_session)
