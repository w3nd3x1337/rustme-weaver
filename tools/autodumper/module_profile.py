"""Discover module bindings from live objects, keeping semantic evidence."""
import time
import subprocess
from native_profile import path_string,field,string
from auto_profile import confident_candidate


def enrich(graph,config,roles,mc,local,world):
    evidence=_enrich(graph,config,roles,mc,local,world)
    bound='fireProfile' in evidence
    evidence['no-recoil']={'status':'bound' if bound else 'runtime-pending' if config.get('autoFireHeapSignature') else 'pending' if config.get('autoFireRoots') else 'unavailable',
                           'reason':evidence.get('fireProfileStatus','active weapon profile required') if not bound else 'live weapon profile and recoil field schema'}
    for feature,status in [('no-recoil',bound),('projectile-profile',bound),('world-esp',evidence.get('world-esp',{}).get('status')=='bound'),('hit-feedback',evidence.get('hit-feedback',{}).get('status')=='bound')]:
        config['validatedFeatures']=[f for f in config.get('validatedFeatures',[]) if f!=feature]
        config['unvalidatedFeatures']=[f for f in config.get('unvalidatedFeatures',[]) if f!=feature]
        config['validatedFeatures' if status else 'unvalidatedFeatures'].append(feature)
    if bound:config['runtimePendingFeatures']=[]
    return evidence


def _enrich(graph,config,roles,mc,local,world):
    evidence={}
    from signature_index import resolve
    from native_profile import ensure_schema
    for name in ('ru/rustme/gun/recoil/GunRecoil','ru/rustme/gun/recoil/GunRecoilKeyFrame'):
        if name in graph.classes:
            try:ensure_schema(graph,name)
            except (ValueError,OSError,subprocess.CalledProcessError) as error:evidence.setdefault('recoilSchemaIssues',[]).append(str(error))
    evidence['semanticSignatures']={key:resolve(graph,key,False) for key in ('fire-profile','recoil-curve','recoil-frame','hit-feedback','metabolism','gun-controls','player-profile')}
    for key,role in (('recoil-curve','recoilCurveKlass'),('recoil-frame','recoilFrameKlass')):
        match=evidence['semanticSignatures'][key]
        config[role]=hex(graph.classes[match['anchor']]) if match['status']=='matched' else '0x0'
    from pathlib import Path
    from module_icons import export as export_icons
    try:evidence['icons']=export_icons(graph,config,Path(__file__).resolve().parent.parent/'binding/icons.txt')
    except (ValueError,OSError,KeyError) as error:evidence['icons']={'status':'unavailable','reason':str(error)}
    from module_hit import bind as bind_hit
    try:evidence['hit-feedback']=bind_hit(graph,config,mc,local,world)
    except (ValueError,OSError,KeyError) as error:evidence['hit-feedback']={'status':'unavailable','reason':str(error)}
    from module_items import held_item,skin_materials,stack_roots,held_from_players,local_item
    for feature,probe in [('held-items',lambda:held_item(graph,config,local)),('skins',lambda:skin_materials(graph,config))]:
        try:evidence[feature]=probe()
        except (ValueError,OSError,KeyError) as error:evidence[feature]={'status':'unavailable','reason':str(error)}
        if feature=='held-items' and evidence[feature]['status']!='bound' and not config.get('autoHeldItemPath'):
            try:
                players=[obj for obj in graph.array_list(graph.number(world+config['autoPlayersField'])<<3) if obj and obj!=local]
                evidence[feature]=held_from_players(graph,config,players,roles['entityBaseKlass']['resolvedClass'])
            except (ValueError,OSError,KeyError):pass
        if feature=='held-items':
            try:evidence['local-held-item']=local_item(graph,config,mc,local,world)
            except (ValueError,OSError,KeyError) as error:evidence['local-held-item']={'status':'unavailable','reason':str(error)}
        if feature=='skins' and evidence[feature]['status']=='unavailable' and int(config.get('itemStackKlass','0x0'),0):
            evidence[feature]={'status':'runtime-pending','proof':'exact source PNG content and dimensions; live OpenGL texture validation',
                               'jvmModelBinding':evidence[feature]}
        if evidence[feature]['status']=='bound':
            config['unvalidatedFeatures']=[f for f in config.get('unvalidatedFeatures',[]) if f!=feature]
            config['validatedFeatures']=list(dict.fromkeys(config.get('validatedFeatures',[])+[feature]))
        else:
            config['validatedFeatures']=[f for f in config.get('validatedFeatures',[]) if f!=feature]
            config['unvalidatedFeatures']=list(dict.fromkeys(config.get('unvalidatedFeatures',[])+[feature]))
    stack_roots(graph,config)
    key_class='net/minecraft/client/settings/KeyBinding'
    if key_class in graph.classes:
        try:
            key_mirror=graph.mirror(key_class);f=field(graph,key_class,'KEYBIND_ARRAY');mapping=graph.number(key_mirror+f['offset'])<<3;bindings=[]
            for obj in graph.map_values(mapping):
                if not graph.inherits(graph.name(obj),key_class):continue
                description=string(graph,graph.number(obj+field(graph,key_class,'keyDescription')['offset'])<<3)
                code=graph.number(obj+field(graph,key_class,'keyCode')['offset'],'<i')
                if description.startswith(('key.','rustme.menu.settings.node.keybinding.')) and -100<=code<=350:bindings.append(dict(description=description,code=code))
            if {'forward','sprint','jump'}<={row['description'].rsplit('.',1)[-1] for row in bindings}:
                config['autoKeyMapField']=f['offset'];config['keyBindingKlass']=hex(graph.classes[key_class]);evidence['keyBindings']=bindings
        except (ValueError,OSError,KeyError):pass
    players=set(graph.array_list(graph.number(world+config['autoPlayersField'])<<3))
    lists=[]
    for f,obj,name in graph.references(world):
        if name!='java/util/ArrayList':continue
        try:
            values=graph.array_list(obj)
            if f['offset']!=config['autoPlayersField'] and players<=set(values) and all(not v or graph.inherits(graph.name(v),roles['entityBaseKlass']['resolvedClass']) for v in values):lists.append((len(values),f,obj))
        except (ValueError,OSError):pass
    lists.sort(key=lambda v:-v[0])
    if lists:
        largest=lists[0]
        if len({v[2] for v in lists if v[0]==largest[0]})==1:
            config['autoEntitiesField']=largest[1]['offset'];evidence['worldEntities']=dict(field=largest[1],count=largest[0])
    evidence['world-esp']={'status':'bound' if config.get('autoEntitiesField') and config.get('autoItemMapPath') else 'unavailable',
                           'entitiesField':config.get('autoEntitiesField',0),'nbtAvailable':bool(config.get('autoItemMapPath'))}
    config['autoMapKlasses']=','.join(str(graph.classes[name]) for name in ('java/util/HashMap','java/util/LinkedHashMap','java/util/concurrent/ConcurrentHashMap') if name in graph.classes)
    profile='ru/rustme/network/gun/FireProfilePacketData'
    fire_signature=resolve(graph,'fire-profile')
    config['autoFireHeapSignature']=int(fire_signature['status']=='matched')
    fire_owners=[graph.schemas[name] for name in fire_signature.get('owners',[]) if name in graph.schemas]
    evidence['semanticSignatures']['fire-profile']=fire_signature
    roots=[(entry,f) for entry in fire_owners for f in entry['fields'] if f['access']&8 and f['type'].startswith('L')]
    config['autoFireRoots']=';'.join(str(int(entry['klass'],16))+','+str(f['offset']) for entry,f in roots)
    evidence['fireTypeOwners']=[entry['name'] for entry in fire_owners]
    config['runtimePendingFeatures']=['no-recoil','projectile-profile'] if roots else []
    if config.get('autoActiveItemIdentifier') in ('rock','torch','sleeping_bag'):
        evidence['fireProfileStatus']='non-firearm equipped';return evidence
    required=['hipPitchModifier','hipYawModifier','hipKick','adsPitchModifier','adsYawModifier','adsKick']
    declared={f['name']:f for f in graph.fields(profile)}
    if fire_signature['status']=='matched' and profile in graph.classes and all(name in declared and declared[name]['type']=='F' for name in required):
        paths=graph.paths(local,profile,8,5000)
        from_local=bool(paths)
        if not paths:paths=graph.paths(mc,profile,10,10000)
        if len({obj for obj,_ in paths})==1:
            obj,steps=paths[0]
            try:
                serialized=path_string(graph,local if from_local else mc,steps)
                if from_local:serialized=config['autoLocalPath']+';'+serialized
                config['autoFireMinecraftPath']=serialized;config['fireProfileKlass']=hex(graph.classes[profile]);evidence['fireProfile']=dict(path=steps,fromLocal=from_local,object=hex(obj))
                config['unvalidatedFeatures']=[f for f in config['unvalidatedFeatures'] if f not in ('projectile-profile','no-recoil')];config['validatedFeatures']+=['projectile-profile','no-recoil'];return evidence
            except ValueError:pass
        holder=confident_candidate(roles.get('fireHolderKlass',{}),.95,.1)
        if holder:
            root=graph.mirror(holder);paths=[]
            for f,obj,name in graph.references(root,True,holder):
                for target,steps in graph.paths(obj,profile,4,800):paths.append((target,[f]+steps))
            unique={target for target,_ in paths}
            if len(unique)==1:
                target,steps=paths[0];config['fireHolderKlass']=hex(graph.classes[holder]);config['fireProfileKlass']=hex(graph.classes[profile]);config['autoFirePath']=path_string(graph,root,steps)
                evidence['fireProfile']=dict(holder=holder,path=steps,object=hex(target))
                config['unvalidatedFeatures']=[f for f in config['unvalidatedFeatures'] if f not in ('projectile-profile','no-recoil')];config['validatedFeatures']+=['projectile-profile','no-recoil']
                return evidence
        matches=[];deadline=time.monotonic()+25
        print('Определяю активный профиль оружия для модулей...',flush=True)
        for name,entry in graph.schemas.items():
            if time.monotonic()>deadline:break
            refs=[f for f in entry['fields'] if f['access']&8 and f['type'].startswith('L')]
            if not refs or not name.startswith(('rustme/','ru/rustme/')):continue
            try:mirror=graph.mirror(name)
            except (ValueError,OSError):continue
            for f in refs:
                try:
                    obj=graph.number(mirror+f['offset'])<<3
                    if graph.name(obj)!=profile:continue
                    values=[graph.number(obj+declared[n]['offset'],'<f') for n in required]
                    if any(not -1000<=v<=1000 for v in values):continue
                    weapon=string(graph,graph.number(obj+field(graph,profile,'weaponId')['offset'])<<3)
                    uuid=string(graph,graph.number(obj+field(graph,profile,'weaponUuid')['offset'])<<3)
                    if weapon and uuid:matches.append(dict(holder=name,field=f,weapon=weapon,uuid=uuid,object=hex(obj)))
                except (ValueError,OSError,KeyError):continue
        if len(matches)==1:
            found=matches[0];config['fireHolderKlass']=hex(graph.classes[found['holder']]);config['fireHolderKlassField']=found['field']['name'];config['fireProfileKlass']=hex(graph.classes[profile]);evidence['fireProfile']=found
            config['unvalidatedFeatures']=[f for f in config['unvalidatedFeatures'] if f not in ('projectile-profile','no-recoil')]
            config['validatedFeatures']+=['projectile-profile','no-recoil']
        else:evidence['fireProfileCandidates']=matches
    else:evidence['fireProfileStatus']='named field schema unavailable'
    return evidence
