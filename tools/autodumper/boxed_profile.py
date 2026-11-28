"""Discover the boxed-number runtime from live object identities and geometry."""
import collections
import math
import struct
import re
import subprocess
from auto_profile import LiveGraph
from boxed_decoder import bounds, candidates
from native_profile import path_string,ensure_schema


def numeric_fields(graph, obj):
    result=[]
    for f,value,name in graph.references(obj):
        if name in ('java/lang/Integer','java/lang/Long'):
            result.append(dict(field=f,type=name,value=graph.number(value+(12 if name.endswith('Integer') else 16),'<I' if name.endswith('Integer') else '<Q')))
    return result


def descendants(graph, start, excluded=(), depth=3, limit=1000):
    queue=collections.deque([(start,[])]);seen=set()
    while queue and len(seen)<limit:
        obj,path=queue.popleft()
        if obj in seen or obj in excluded:continue
        seen.add(obj);yield obj,path
        if len(path)>=depth:continue
        for f,value,name in graph.references(obj):
            if name.startswith(('rustme/','ru/rustme/')):
                queue.append((value,path+[f]))


def core(graph, roles, previous=None):
    matches=[]
    expected={c['name'] for c in roles.get('minecraftKlass',{}).get('candidates',[])}
    for candidate in roles.get('layoutRootKlass',{}).get('candidates',[]):
        root=candidate['name']
        for root_field,owner,_ in graph.references(graph.mirror(root),True,root):
            for mc_field,mc,mc_name in graph.references(owner):
                if mc_name not in expected:continue
                for profile,profile_path in graph.paths(mc,'com/mojang/authlib/GameProfile',2,600):
                    if len(profile_path)!=2:continue
                    local=graph.number(mc+profile_path[0]['offset'])<<3
                    boxes=[]
                    for box,steps in descendants(graph,local,(mc,),2,400):
                        if not steps:continue
                        nums=numeric_fields(graph,box)
                        if len(nums)!=len(list(graph.references(box))) or not 6<=len(nums)<=12:continue
                        partitions=bounds(nums)
                        if len(partitions)==1:boxes.append((box,steps,partitions[0]))
                    if len(boxes)==1:
                        matches.append(dict(root=root,rootField=root_field,owner=owner,mc=mc,mcField=mc_field,local=local,
                                            localPath=[profile_path[0]],profilePath=[profile_path[1]],box=boxes[0][0],boundsPath=boxes[0][1],bounds=boxes[0][2]))
    if len(matches)!=1:raise ValueError('Boxed core: unique Minecraft/local/AABB chain not confirmed ('+str(len(matches))+')')
    result=matches[0];local_name=graph.name(result['local']);first=result['boundsPath'][0]
    entity=None;name=local_name
    while name in graph.schemas:
        schema=graph.schemas[name]
        if any(f['offset']==first['offset'] and f['name']==first['name'] for f in schema['fields']):entity=name;break
        name=graph.names.get(int(schema['superKlass'],16))
    if not entity:raise ValueError('Boxed core: entity declaring class unavailable')
    result['entityClass']=entity
    worlds=[]
    for obj,path in descendants(graph,result['local'],(result['mc'],),3,800):
        for f,value,name in graph.references(obj):
            if name!='java/util/ArrayList':continue
            players=graph.array_list(value)
            if result['local'] not in players:continue
            if all(p and graph.inherits(graph.name(p),entity) and any(t=='com/mojang/authlib/GameProfile' for _,_,t in graph.references(p)) for p in players):
                worlds.append((obj,path,f,players))
    if len(worlds)>1 and previous:
        published={int(row.split(',')[0]):row.split(',')[1] for row in previous.get('autoDumpClasses','').split(';') if row}
        old_world=published.get(int(previous.get('worldBaseKlass','0x0'),0))
        proved=[row for row in worlds if graph.name(row[0])==old_world and row[2]['offset']==previous.get('autoPlayersField')]
        if len(proved)==1:worlds=proved
    if len(worlds)!=1:raise ValueError('Boxed core: world player list is empty or ambiguous ('+str(len(worlds))+')')
    result.update(world=worlds[0][0],worldPath=worlds[0][1],playersField=worlds[0][2],players=worlds[0][3])
    return result


def camera(graph, roles):
    preferred=[c['name'] for c in roles.get('cameraKlass',{}).get('candidates',[])]
    names=preferred+[name for name,entry in graph.schemas.items() if name.startswith('rustme/') and name not in preferred and 3<=sum(bool(f['access']&8) and f['type'].startswith('L') for f in entry['fields'])<=30]
    matches=[]
    for name in names:
        found={};slots=[]
        try:
            for f,obj,typ in graph.references(graph.mirror(name),True,name):
                if typ in ('java/nio/DirectFloatBufferU','java/nio/DirectFloatBufferS') and graph.number(obj+32)==16:
                    values=struct.unpack('<16f',graph.memory.read(graph.memory.q(obj+16),64))
                    if not all(math.isfinite(v) for v in values):continue
                    kind='projection' if abs(values[11]+1)<.01 and abs(values[15])<.01 and values[0]>0 and values[5]>0 else 'view' if abs(values[15]-1)<.01 else None
                    if kind:found.setdefault(kind,[]).append(f);slots.append(f['offset'])
                elif typ in ('java/nio/DirectIntBufferU','java/nio/DirectIntBufferS') and graph.number(obj+32)>=4:
                    viewport=struct.unpack('<4i',graph.memory.read(graph.memory.q(obj+16),16))
                    if viewport[0]==viewport[1]==0 and 100<=viewport[2]<=32768 and 100<=viewport[3]<=32768:found.setdefault('viewport',[]).append(f);slots.append(f['offset'])
        except (ValueError,OSError):continue
        if all(len(found.get(k,[]))==1 for k in ('projection','view','viewport')):matches.append((name,slots))
    if len(matches)!=1:raise ValueError('Boxed camera: matrix holder is empty or ambiguous ('+str(len(matches))+')')
    return matches[0]


def renderer(graph, state):
    b=state['bounds'];center=[(b[i][0]+b[i+3][0])*.5 for i in range(3)];center[1]=b[1][0]
    matches=[];evidence=[]
    for obj,path in descendants(graph,state['mc'],(state['local'],state['world']),3,1500):
        nums=numeric_fields(graph,obj)
        if not 6<=len(nums)<=36:continue
        values=candidates(nums)
        groups=[[row for row in values if abs(row[0]-axis)<1e-6] for axis in center]
        if any(groups):evidence.append(dict(name=graph.name(obj),path=path,groups=groups))
        if any(len(g)!=2 for g in groups):continue
        ordered=[groups[axis][triplet] for triplet in range(2) for axis in range(3)]
        mask=0
        for row in ordered:
            if mask&row[1]:break
            mask|=row[1]
        else:matches.append((obj,path,ordered))
    if len(matches)!=1:raise ValueError('Boxed origins: renderer origins are empty or ambiguous ('+str(len(matches))+'). Candidates: '+str(evidence)[:3500])
    return matches[0]


def inspect(snapshot,cache,roles):
    graph=LiveGraph(snapshot,cache)
    try:
        state=core(graph,roles)
        print('Boxed local bounds:',[row[0] for row in state['bounds']],flush=True)
        state['camera']=camera(graph,roles)
        print('Boxed camera:',state['camera'],flush=True)
        state['renderer']=renderer(graph,state)
        graph.memory.validate_start(cache['processStartUtcTicks'])
        return state
    finally:graph.memory.close()


def materialize(snapshot,cache,report,baseline,base_session):
    from native_discovery import gui_roles
    from game_settings import capture
    from module_profile import enrich
    graph=LiveGraph(snapshot,cache)
    try:
        state=core(graph,report['roles'],base_session);camera_name,slots=camera(graph,report['roles']);render_obj,render_path,origins=renderer(graph,state)
        gui_roles(snapshot,baseline,base_session,report)
        config={key:'0x0' for key in base_session if key.endswith('Klass') or key=='hitMarkerObject'}
        config.update(processId=cache['processId'],processStartUtcTicks=cache['processStartUtcTicks'],klassBase='0x0',klassShift=3,oopShift=3,
                      arrayListSize=16,arrayListData=20,layoutVersion='auto-native-v1',runtimeReady=True,
                      migrationStatus='validated-boxed-core',moduleMigrationComplete=False)
        for key,role in report['roles'].items():
            name=role.get('previousClass','')
            if not name.startswith('rustme/') and name in graph.classes:config[key]=hex(graph.classes[name])
        actual={'minecraftKlass':graph.name(state['mc']),'layoutRootKlass':state['root'],'layoutRootOwnerKlass':graph.name(state['owner']),
                'entityBaseKlass':state['entityClass'],'boundsKlass':graph.name(state['box']),'worldBaseKlass':graph.name(state['world']),
                'renderManagerKlass':graph.name(render_obj),'cameraKlass':camera_name,'stringKlass':'java/lang/String',
                'arrayListKlass':'java/util/ArrayList','boxedIntegerKlass':'java/lang/Integer','boxedLongKlass':'java/lang/Long',
                'directFloatBufferKlass':'java/nio/DirectFloatBufferU','directIntBufferKlass':'java/nio/DirectIntBufferU',
                'profileKlass':'com/mojang/authlib/GameProfile','metabolismKlass':'ru/rustme/network/metabolism/MetabolismStorage',
                'fireProfileKlass':'ru/rustme/network/gun/FireProfilePacketData'}
        for key in ('guiScreenKlass','guiContainerKlass'):actual[key]=report['roles'][key]['resolvedClass']
        for key,name in actual.items():
            if name in graph.classes:config[key]=hex(graph.classes[name])
        config.update(layoutRootStaticOffset=state['rootField']['offset'],
            autoMinecraftPath=path_string(graph,state['owner'],[state['mcField']]),autoLocalPath=path_string(graph,state['mc'],state['localPath']),
            autoWorldPath=path_string(graph,state['local'],state['worldPath']),autoBoundsPath=path_string(graph,state['local'],state['boundsPath']),
            autoRendererPath=path_string(graph,state['mc'],render_path),autoNamePath=path_string(graph,state['local'],state['profilePath']),
            autoPlayersField=state['playersField']['offset'],autoRequiresRenderAxisVote=1,autoCameraSlots=','.join(map(str,slots)),
            autoBoundsOffsets=','.join(str(row[2][0]) for row in state['bounds']),autoOriginOffsets=','.join(str(row[2][0]) for row in origins),
            autoBoundsDecoders=';'.join(','.join(map(str,row[2])) for row in state['bounds']),
            autoOriginDecoders=';'.join(','.join(map(str,row[2])) for row in origins),autoScreenOffset=0,
            autoTimerPath='',autoTimerField=0,autoHitMarkerObject='0x0',autoSettingsPath='',autoHeldItemPath='',autoItemMapPath='',autoItemTagStringPath='')
        for key,target,start,depth in [('autoControlsPath','ru/rustme/gun/action/input/GunControls',state['local'],3),
                                       ('autoMetabolismPath','ru/rustme/network/metabolism/MetabolismStorage',state['mc'],8)]:
            found=graph.paths(start,target,depth,5000)
            config[key]=path_string(graph,start,found[0][1]) if len({obj for obj,_ in found})==1 else ''
        settings=capture(graph.memory)
        if not settings:raise ValueError('Boxed core: active input settings were not found')
        config['autoSettingsFile']=settings['path']
        schema_issues=[]
        for named in ('ru/rustme/network/gun/FireProfilePacketData','ru/rustme/network/metabolism/MetabolismStorage'):
            try:ensure_schema(graph,named)
            except (ValueError,OSError,subprocess.CalledProcessError) as error:schema_issues.append(str(error))
        config['validatedFeatures']=['camera','player-bounds','player-names','settings']
        if config['autoMetabolismPath']:config['validatedFeatures'].append('metabolism')
        config['unvalidatedFeatures']=['held-items','projectile-profile','no-recoil','world-time','auto-sprint','fast-loot','fast-shoot','skins','hit-feedback']
        module_roles={'entityBaseKlass':{'resolvedClass':state['entityClass']}}
        config['moduleBindings']=enrich(graph,config,module_roles,state['mc'],state['local'],state['world'])
        config['liveFields']=';'.join(f"{int(cl['klass'],16)},{f['offset']},{f['name']}" for cl in snapshot['classes'] for f in cl['fields'] if re.fullmatch(r'[A-Za-z0-9_$]+',f['name']))
        config['liveRefs']=';'.join(f"{int(cl['klass'],16)},{f['offset']}" for cl in snapshot['classes'] for f in cl['fields'] if not f['access']&8 and f['type'].startswith(('L','[')))
        config['liveArrays']=';'.join(f"{int(cl['klass'],16)},{f['offset']}" for cl in snapshot['classes'] for f in cl['fields'] if not f['access']&8 and f['type'].startswith(('[L','[[')))
        graph.memory.validate_start(cache['processStartUtcTicks'])
        report.update(status='boxed-core-bound',sourcePublicationAllowed=True,validatedFeatures=config['validatedFeatures'],moduleMigrationComplete=False)
        for key,name in actual.items():report['roles'].setdefault(key,{}).update(status='live-validated',resolvedClass=name)
        return config,dict(bounds=state['bounds'],origins=origins,modules=config['moduleBindings'],schemaIssues=schema_issues)
    finally:graph.memory.close()
