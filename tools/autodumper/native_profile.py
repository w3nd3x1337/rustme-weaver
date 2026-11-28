import collections
import hashlib
import json
import math
from pathlib import Path
import re
import struct
import subprocess

from auto_profile import LiveGraph,confident_candidate


def ensure_schema(graph,name):
    if (name in graph.schemas and graph.schemas[name]['fields']) or name not in graph.classes:return
    tool=Path(__file__).resolve().parent.parent/'binding/FieldDump.exe'
    output=subprocess.check_output([str(tool),name,'--pid',str(graph.cache['processId']),'--all'],cwd=tool.parent.parent.parent,encoding='utf-8',errors='replace',stderr=subprocess.DEVNULL)
    fields=[]
    for line in output.splitlines():
        match=re.fullmatch(r'\s*(s)?\s+0x([0-9A-Fa-f]+)\s+(\S+)\s+([A-Za-z0-9_$]+)(?:\s+.*)?',line)
        if match:fields.append({'name':match[4],'type':match[3],'offset':int(match[2],16),'access':8 if match[1] else 0})
    if not fields:raise ValueError('Required JVM schema unavailable: '+name)
    entry={'name':name,'klass':hex(graph.classes[name]),'superKlass':hex(graph.memory.q(graph.classes[name]+graph.memory.super_offset)),'fields':fields}
    if name in graph.schemas:graph.schemas[name].update(entry)
    else:graph.schemas[name]=entry;graph.snapshot['classes'].append(entry)
    graph.snapshot['unresolvedClasses']=[c for c in graph.snapshot.get('unresolvedClasses',[]) if c['name']!=name]


def fingerprint(entry):
    return hashlib.sha256(json.dumps(sorted((f['name'],f['type'],f['offset'],f['access']) for f in entry['fields'])).encode()).hexdigest()


def field(graph, name, key):
    found=[f for f in graph.fields(name) if f['name']==key]
    if len(found)!=1:raise ValueError('Ambiguous/missing field '+name+'.'+key)
    return found[0]


def reference(graph,obj,key):
    return graph.number(obj+field(graph,graph.name(obj),key)['offset'])<<3


def string(graph,obj):
    if graph.name(obj)!='java/lang/String':raise ValueError('Not a Java string')
    # String's field metadata may be cleared by this runtime. Validate its
    # compact-string representation independently of the metadata stream.
    data=graph.number(obj+20)<<3;length=graph.number(data+12)
    if length>4096:raise ValueError('String is too long')
    coder=graph.number(obj+16,'<B')
    if coder not in (0,1):raise ValueError('Invalid compact-string coder')
    if coder==1 and length%2:raise ValueError('Invalid UTF-16 byte count')
    raw=graph.memory.read(data+16,length) if length else b''
    return raw.decode('latin1' if coder==0 else 'utf-16-le')


def path_rows(graph,start,path):
    obj=start;result=[]
    for name in path:
        if name.startswith('['):raise ValueError('An array element is not a stable root path')
        f=field(graph,graph.name(obj),name)
        obj=graph.number(obj+f['offset'])<<3
        if not obj:raise ValueError('Root path currently null')
        result.append(dict(f,owner=graph.name(obj)))
    return obj,result


def path_string(graph,start,path):
    obj=start;result=[]
    for step in path:
        if step.get('kind')=='map-value':
            target=graph.name(step['object']);matches=[v for v in graph.map_values(obj) if graph.name(v)==target]
            if len(set(matches))!=1:raise ValueError('Map value class is ambiguous: '+target)
            obj=matches[0]
        elif step.get('kind')=='list-value':
            target=graph.name(step['object']);matches=[v for v in graph.array_list(obj) if graph.name(v)==target]
            if len(set(matches))!=1:raise ValueError('List value class is ambiguous: '+target)
            obj=matches[0]
        else:obj=graph.number(obj+step['offset'])<<3
        name=graph.name(obj)
        if not obj or not name:raise ValueError('Invalid path target')
        result.append(str(step['offset'])+','+str(graph.number(obj+8)<<3))
    return ';'.join(result)


def fast_map(graph,obj):
    if graph.name(obj)!='it/unimi/dsi/fastutil/objects/Object2ObjectOpenHashMap':raise ValueError('Not a fastutil object map')
    keys=reference(graph,obj,'key');values=reference(graph,obj,'value');count=graph.number(keys+12)
    if count>8192 or graph.number(values+12)!=count:raise ValueError('Map capacity mismatch')
    for i in range(count):
        key=graph.number(keys+16+i*4)<<3
        value=graph.number(values+16+i*4)<<3
        if key:yield key,value


def descendants(graph,obj,target,max_depth=4):
    return graph.paths(obj,target,max_depth)


def materialize(snapshot,cache,report,semantic_graph,base_session):
    graph=LiveGraph(snapshot,cache)
    try:
        schema_issues=[]
        for name in ('ru/rustme/network/gun/FireProfilePacketData',):
            try:ensure_schema(graph,name)
            except (ValueError,subprocess.CalledProcessError) as error:schema_issues.append(str(error))
        roles=report['roles'];mc=int(roles['minecraftKlass']['object'],16);local=int(report['localPlayerObject'],16)
        world=int(roles['worldBaseKlass']['object'],16);renderer=int(roles['renderManagerKlass']['object'],16)
        confirmed={role:value['resolvedClass'] for role,value in roles.items() if value.get('status')=='live-validated'}
        confirmed['stringKlass']='java/lang/String'
        for role,name in [('fireProfileKlass','ru/rustme/network/gun/FireProfilePacketData'),('settingsKlass','ru/rustme/settings/Settings')]:
            if name in graph.classes:confirmed[role]=name
        config={key:'0x0' for key in base_session if key.endswith('Klass') or key in ('hitMarkerObject',)}
        config.update(processId=cache['processId'],processStartUtcTicks=cache['processStartUtcTicks'],klassBase='0x0',klassShift=3,oopShift=3,
                      arrayListSize=16,arrayListData=20,layoutVersion='auto-native-v1',runtimeReady=True,
                      sourceDump=str(snapshot.get('sourceDump','')),migrationStatus='semantic-native-core')
        config['moduleMigrationComplete']=False
        config['validatedFeatures']=['camera','player-bounds','player-names','settings','metabolism']
        config['unvalidatedFeatures']=['held-items','projectile-profile','no-recoil','world-time','auto-sprint','fast-loot','fast-shoot','skins','hit-feedback']
        from game_settings import capture
        input_settings=capture(graph.memory)
        if input_settings:
            config['autoSettingsFile']=input_settings['path'];config['autoSettingsSource']='active-profile/settings.json'
        for key,name in confirmed.items():config[key]=hex(graph.classes[name])
        root=roles['layoutRootKlass'];owner=roles['layoutRootOwnerKlass']
        config['layoutRootStaticOffset']=root['path'][0]['offset']
        config['autoMinecraftPath']=path_string(graph,int(owner['object'],16),owner['path'])
        config['autoLocalPath']=path_string(graph,mc,roles['entityBaseKlass']['path'])
        config['autoWorldPath']=path_string(graph,local,roles['worldBaseKlass']['path'])
        config['autoBoundsPath']=path_string(graph,local,roles['boundsKlass']['path'])
        config['autoRendererPath']=path_string(graph,mc,roles['renderManagerKlass']['path'])
        config['autoPlayersField']=report['worldPlayerList']['offset']
        bounds=report['decoders']['bounds']
        if bounds['axisAssignment'] not in ('validated-user-forward-calibration','validated-against-named-packet','validated-keybinding-motion','validated-render-adaptive-basis'):
            raise ValueError('Coordinate semantics are unverified')
        config['autoRequiresRenderAxisVote']=int(bounds['axisAssignment']=='validated-render-adaptive-basis')
        config['autoBoundsOffsets']=','.join(str(f['offset']) for f in bounds['fields'])
        config['autoOriginOffsets']=','.join(str(f['offset']) for f in report['decoders']['origins']['fields'])
        for key,target,start,depth in [('autoNamePath','com/mojang/authlib/GameProfile',local,2),
                                       ('autoControlsPath','ru/rustme/gun/action/input/GunControls',local,3)]:
            paths=descendants(graph,start,target,depth)
            config[key]=path_string(graph,start,paths[0][1]) if len(paths)==1 else ''
        config['autoScreenOffset']=report['screenPath'][0]['offset']
        known={node['type']:node for node in semantic_graph if node['path'] and node['path'][0]!='local' and not any(step.startswith('[') for step in node['path'])}
        for key,target in [('autoSettingsPath','ru/rustme/settings/Settings'),('autoMetabolismPath','ru/rustme/network/metabolism/MetabolismStorage')]:
            if key=='autoSettingsPath' and input_settings:config[key]='';continue
            node=known.get(target)
            if node:
                obj,path=path_rows(graph,mc,node['path']);config[key]=path_string(graph,mc,path)
            else:
                found=graph.paths(mc,target,8,5000)
                config[key]=path_string(graph,mc,found[0][1]) if len(found)==1 else ''
        if not input_settings and not config.get('autoSettingsPath'):
            root_name=roles['layoutRootKlass']['resolvedClass'];root_mirror=graph.mirror(root_name);matches=[]
            for f,obj,name in graph.references(root_mirror,True,root_name):
                for _,steps in graph.paths(obj,'ru/rustme/settings/Settings',8,4000):matches.append([f]+steps)
            if len(matches)==1:config['autoSettingsGlobalPath']=path_string(graph,root_mirror,matches[0])
        if not input_settings and not config.get('autoSettingsPath') and not config.get('autoSettingsGlobalPath'):
            found=graph.paths(mc,'ru/rustme/settings/data/GeneralSettingsCategory',10,15000)
            if len(found)==1:config['autoGeneralSettingsPath']=path_string(graph,mc,found[0][1])
        timer=[]
        for f,obj,name in graph.references(mc):
            numbers=[n for n in graph.fields(name) if not n['access']&8]
            floats=[(n,graph.number(obj+n['offset'],'<f')) for n in numbers if n['type']=='F']
            if sum(n['type']=='J' for n in numbers)==1 and len(floats)==3 and sum(0<=v<=1.01 for _,v in floats)>=2:
                intervals=[n for n,v in floats if 40<=v<=60]
                if len(intervals)==1:timer.append((f,obj,name,intervals[0]))
        if len(timer)==1:
            f,obj,name,interval=timer[0];config['timerKlass']=hex(graph.classes[name]);config['autoTimerPath']=path_string(graph,mc,[f]);config['autoTimerField']=interval['offset']
            confirmed['timerKlass']=name
        else:config['autoTimerPath']='';config['autoTimerField']=0
        marker_candidates=[node for node in semantic_graph if any(f['field']=='implements' and f['type']=='J' for f in node['numbers']) and any(f['field']=='import' and f['type']=='J' for f in node['numbers'])]
        marker_candidates=[node for node in marker_candidates if any(node['type']==r['name'] and r['score']>.9 for r in roles.get('hitMarkerKlass',{}).get('candidates',[]))]
        if len(marker_candidates)==1:
            marker=marker_candidates[0];obj=int(marker['object'],16);clocks=[n for n in marker['numbers'] if n['field'] in ('implements','import')]
            clocks.sort(key=lambda n:n['value'])
            if 0<=clocks[1]['value']-clocks[0]['value']<=2_000_000_000:
                config['hitMarkerKlass']=hex(graph.classes[marker['type']]);confirmed['hitMarkerKlass']=marker['type']
                config['autoHitMarkerObject']=hex(obj);config['autoHitBeginField']=clocks[0]['offset'];config['autoHitEndField']=clocks[1]['offset']
                _,marker_path=path_rows(graph,mc,marker['path'])
                config['autoHitMarkerPath']=path_string(graph,mc,marker_path)
                owner_path=marker['path'][:-1];owner_node=next((node for node in semantic_graph if node['path']==owner_path),None)
                if owner_node:config['hitOwnerKlass']=hex(graph.classes[owner_node['type']]);confirmed['hitOwnerKlass']=owner_node['type']
        stack_class=confident_candidate(roles.get('itemStackKlass',{}),.8,.02)
        stacks=[node for node in semantic_graph if node['type']==stack_class]
        for candidate in [c for c in roles.get('itemStackKlass',{}).get('candidates',[]) if c['name']==stack_class]:
            for obj,_ in graph.paths(local,candidate['name'],2,1000):
                if not any(node['object']==hex(obj) for node in stacks):stacks.append(dict(type=candidate['name'],object=hex(obj)))
        item_samples=[]
        for node in stacks:
            stack=int(node['object'],16)
            for map_obj,map_path in descendants(graph,stack,'it/unimi/dsi/fastutil/objects/Object2ObjectOpenHashMap',5):
                for key,tag in fast_map(graph,map_obj):
                    if graph.name(key)!='java/lang/String':continue
                    if string(graph,key)!='element_name' or not tag:continue
                    values=descendants(graph,tag,'java/lang/String',3)
                    identifiers=[(obj,path,string(graph,obj)) for obj,path in values]
                    identifiers=[value for value in identifiers if re.fullmatch(r'[a-z0-9_]{1,64}',value[2])]
                    if len(identifiers)!=1:continue
                    item_samples.append(dict(stackClass=node['type'],stackObject=hex(stack),compoundClass=next((step['owner'] for step in map_path if step.get('owner') and step['owner']!=node['type']),''),
                                             tagClass=graph.name(tag),mapPath=path_string(graph,stack,map_path),tagPath=path_string(graph,tag,identifiers[0][1]),identifier=identifiers[0][2]))
        if item_samples:
            types={sample['stackClass'] for sample in item_samples}
            if len(types)==1:
                name=types.pop();config['itemStackKlass']=hex(graph.classes[name]);confirmed['itemStackKlass']=name
                config['autoItemMapPath']=item_samples[0]['mapPath'];config['autoItemTagStringPath']=item_samples[0]['tagPath']
                name=item_samples[0]['tagClass'];config['nbtStringKlass']=hex(graph.classes[name]);confirmed['nbtStringKlass']=name
                config['autoItemSamples']=';'.join(sorted(set(sample['identifier'] for sample in item_samples)))
        for key in ('autoItemMapPath','autoItemTagStringPath'):config.setdefault(key,'')
        local_stacks=descendants(graph,local,confirmed.get('itemStackKlass',''),2) if confirmed.get('itemStackKlass') else []
        synthetic_stacks=[value for value in local_stacks if value[1] and value[1][0]['access']&0x1000]
        if len(synthetic_stacks)==1:local_stacks=synthetic_stacks
        config['autoHeldItemPath']=path_string(graph,local,local_stacks[0][1]) if len(local_stacks)==1 else ''
        if len(local_stacks)==1:
            active=next((sample for sample in item_samples if sample['stackObject']==hex(local_stacks[0][0])),None)
            if active:config['autoActiveItemIdentifier']=active['identifier']
        if config['autoHeldItemPath'] and config['autoItemMapPath']:
            config['unvalidatedFeatures']=[f for f in config['unvalidatedFeatures'] if f!='held-items'];config['validatedFeatures'].append('held-items')
        from module_profile import enrich
        module_evidence=enrich(graph,config,roles,mc,local,world)
        config['moduleBindings']=module_evidence
        config['liveFields']=';'.join(f"{int(cl['klass'],16)},{f['offset']},{f['name']}" for cl in snapshot['classes'] for f in cl['fields'] if re.fullmatch(r'[A-Za-z0-9_$]+',f['name']))
        config['liveRefs']=';'.join(f"{int(cl['klass'],16)},{f['offset']}" for cl in snapshot['classes'] for f in cl['fields'] if not f['access']&8 and f['type'].startswith(('L','[')))
        config['liveArrays']=';'.join(f"{int(cl['klass'],16)},{f['offset']}" for cl in snapshot['classes'] for f in cl['fields'] if not f['access']&8 and f['type'].startswith(('[L','[[')))
        config['autoCameraSlots']=','.join(str(f['offset']) for f in graph.fields(confirmed['cameraKlass']) if f['access']&8 and f['type'].startswith(('L','[')))
        graph.memory.validate_start(cache['processStartUtcTicks'])
        return config,dict(roles=confirmed,itemEvidence=item_samples,modules=module_evidence,schemaIssues=schema_issues)
    finally:graph.memory.close()
