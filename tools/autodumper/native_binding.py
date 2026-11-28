"""Relocate a validated native semantic profile; never guess numeric semantics."""
import copy
import json
import re
from pathlib import Path


def make_profile(session, snapshot):
    names={int(row['klass'],16):row['name'] for row in snapshot['classes']+snapshot.get('unresolvedClasses',[])}
    profile={'version':1,'session':copy.deepcopy(session),'classes':names,'schemas':snapshot['classes']}
    return profile


def relocate(profile,snapshot,cache):
    old={int(key):value for key,value in profile['classes'].items()}
    current=dict(zip(cache['names'],cache['addresses']))
    before={row['name']:row for row in profile['schemas']}
    after={row['name']:row for row in snapshot['classes']}
    session=copy.deepcopy(profile['session'])
    def address(value):
        number=int(str(value),0)
        if not number:return '0x0'
        name=old.get(number)
        if name not in current:raise ValueError('Native profile class missing: '+str(name))
        return current[name]
    def offset(owner,value,static=False):
        previous=[f for f in before[owner]['fields'] if f['offset']==int(value) and bool(f['access']&8)==static]
        if not previous:
            parent=old.get(int(before[owner]['superKlass'],16))
            if parent in before:return offset(parent,value,static)
        if len(previous)!=1:raise ValueError('Ambiguous semantic field: '+owner+'.'+str(value))
        f=previous[0]
        matches=[n for n in after[owner]['fields'] if n['name']==f['name'] and n['type']==f['type'] and (n['access']&8)==(f['access']&8)]
        if len(matches)!=1:raise ValueError('Semantic field no longer matches: '+owner+'.'+f['name'])
        return matches[0]['offset']
    def role_name(key):return old[int(str(profile['session'][key]),0)]
    starts={'autoMinecraftPath':'layoutRootOwnerKlass','autoLocalPath':'minecraftKlass','autoWorldPath':'entityBaseKlass',
            'autoBoundsPath':'entityBaseKlass','autoRendererPath':'minecraftKlass','autoNamePath':'entityBaseKlass',
            'autoSettingsPath':'minecraftKlass','autoMetabolismPath':'minecraftKlass','autoControlsPath':'entityBaseKlass',
            'autoTimerPath':'minecraftKlass','autoHeldItemPath':'entityBaseKlass','autoItemMapPath':'itemStackKlass',
            'autoItemTagStringPath':'nbtStringKlass','autoSettingsGlobalPath':'layoutRootKlass','autoFirePath':'fireHolderKlass','autoFireMinecraftPath':'minecraftKlass',
            'autoHitMarkerPath':'minecraftKlass','autoLocalHeldItemPath':'minecraftKlass',
            'autoLocalItemMapPath':'itemStackKlass','autoLocalItemTagStringPath':'localItemTagKlass'}
    for key,role in starts.items():
        if not session.get(key):continue
        owner=role_name(role);steps=[]
        if role=='entityBaseKlass':owner=old[int(profile['session']['autoLocalPath'].split(';')[-1].split(',')[1])]
        for step_index,step in enumerate(session[key].split(';')):
            value,target=step.split(',');target=int(target)
            if int(value) in (0xffff0,0xffff1):
                steps.append(value+','+str(int(address(target),16)));owner=old[target];continue
            static=step_index==0 and key in ('autoSettingsGlobalPath','autoFirePath')
            # Fields can be inherited from the base entity class.
            while not any(f['offset']==int(value) and bool(f['access']&8)==static for f in before[owner]['fields']):
                parent=int(before[owner]['superKlass'],16)
                if parent not in old:raise ValueError('Missing path field '+key+': '+owner+'+'+value)
                owner=old[parent]
            steps.append(str(offset(owner,value,static))+','+str(int(address(target),16)))
            owner=old[target]
        session[key]=';'.join(steps)
    for key,role in [('layoutRootStaticOffset','layoutRootKlass'),('autoPlayersField','worldBaseKlass'),
                     ('autoTimerField','timerKlass'),('autoScreenOffset','minecraftKlass'),('autoEntitiesField','worldBaseKlass'),('autoKeyMapField','keyBindingKlass')]:
        if session.get(key):session[key]=offset(role_name(role),session[key],key in ('layoutRootStaticOffset','autoKeyMapField'))
    for key in ('autoHitBeginField','autoHitEndField'):
        if session.get(key):session[key]=offset(role_name('hitMarkerKlass'),session[key])
    for key,role,static in [('autoSkinCacheField','skinLoaderKlass',True),('autoSkinNameField','skinModelKlass',False),('autoSkinTexturesField','skinModelKlass',False)]:
        if session.get(key):session[key]=offset(role_name(role),session[key],static)
    for key,role in [('autoBoundsOffsets','boundsKlass'),('autoOriginOffsets','renderManagerKlass'),('autoCameraSlots','cameraKlass')]:
        session[key]=','.join(str(offset(role_name(role),value,key=='autoCameraSlots')) for value in session[key].split(','))
    for key in ('autoItemMutableRoots','autoItemComponentRoots'):
        if session.get(key):session[key]=','.join(str(offset(role_name('itemStackKlass'),value)) for value in session[key].split(','))
    for key,role in [('autoBoundsDecoders','boundsKlass'),('autoOriginDecoders','renderManagerKlass'),('autoHitDecoders','hitMarkerKlass')]:
        if session.get(key):
            rows=[]
            for row in session[key].split(';'):
                low,high,rotation,width=map(int,row.split(','))
                rows.append(','.join(map(str,(offset(role_name(role),low),offset(role_name(role),high) if high else 0,rotation,width))))
            session[key]=';'.join(rows)
    for key in list(session):
        if key.endswith('Klass'):session[key]=address(session[key])
    if session.get('autoFireRoots'):
        rows=[]
        for row in session['autoFireRoots'].split(';'):
            owner,value=row.split(',');rows.append(str(int(address(owner),16))+','+str(offset(old[int(owner)],value,True)))
        session['autoFireRoots']=';'.join(rows)
    # Heap object addresses are never portable across launches or collections.
    session['autoHitMarkerObject']='0x0'
    session['processId']=cache['processId'];session['processStartUtcTicks']=cache['processStartUtcTicks']
    session['liveFields']=';'.join(f"{int(c['klass'],16)},{f['offset']},{f['name']}" for c in snapshot['classes'] for f in c['fields'] if re.fullmatch(r'[A-Za-z0-9_$]+',f['name']))
    session['liveRefs']=';'.join(f"{int(c['klass'],16)},{f['offset']}" for c in snapshot['classes'] for f in c['fields'] if not f['access']&8 and f['type'].startswith(('L','[')))
    session['liveArrays']=';'.join(f"{int(c['klass'],16)},{f['offset']}" for c in snapshot['classes'] for f in c['fields'] if not f['access']&8 and f['type'].startswith(('[L','[[')))
    session['migrationStatus']='validated-native-core'
    session.setdefault('validatedFeatures',['camera','player-bounds','player-names','settings','metabolism'])
    session.setdefault('unvalidatedFeatures',['held-items','projectile-profile','no-recoil','world-time','auto-sprint','fast-loot','fast-shoot','skins','hit-feedback'])
    session['moduleBindings']=refresh_modules(session,snapshot,cache)
    return session


def refresh_modules(session,snapshot,cache):
    from auto_profile import LiveGraph
    from native_profile import string
    from module_profile import enrich
    graph=LiveGraph(snapshot,cache)
    try:
        names={int(row['klass'],16):row['name'] for row in snapshot['classes']}
        def follow(obj,key):
            for step in session[key].split(';'):
                offset,target=map(int,step.split(','))
                if offset==0xffff0:
                    matches=[value for value in graph.map_values(obj) if graph.classes.get(graph.name(value))==target]
                    if len(set(matches))!=1:raise ValueError('Ambiguous semantic map value: '+key)
                    obj=matches[0]
                elif offset==0xffff1:
                    matches=[value for value in graph.array_list(obj) if graph.classes.get(graph.name(value))==target]
                    if len(set(matches))!=1:raise ValueError('Ambiguous semantic list value: '+key)
                    obj=matches[0]
                else:obj=graph.number(obj+offset)<<3
                if graph.classes.get(graph.name(obj))!=target:raise ValueError('Live path changed: '+key)
            return obj
        owner=graph.number(graph.mirror(names[int(session['layoutRootKlass'],0)])+session['layoutRootStaticOffset'])<<3
        mc=follow(owner,'autoMinecraftPath');local=follow(mc,'autoLocalPath');world=follow(local,'autoWorldPath')
        session.pop('autoActiveItemIdentifier',None)
        roles={'entityBaseKlass':{'resolvedClass':names[int(session['entityBaseKlass'],0)]}}
        evidence=enrich(graph,session,roles,mc,local,world)
        return evidence
    finally:graph.memory.close()


def bind_profile(snapshot,cache,folder):
    required=['minecraftKlass','entityBaseKlass','boundsKlass','renderManagerKlass','layoutRootKlass','layoutRootOwnerKlass']
    for path in sorted(Path(folder).glob('*.json'),key=lambda p:p.stat().st_mtime,reverse=True):
        try:
            profile=json.loads(path.read_text(encoding='utf-8-sig'))
            if not isinstance(profile,dict):continue
            classes=profile.get('classes');session=profile.get('session')
            if not isinstance(classes,dict) or not isinstance(session,dict):continue
            if not all(session.get(key) for key in required):continue
            names={int(k):v for k,v in classes.items()}
            if not all(names.get(int(session[key],0)) in cache['names'] for key in required):continue
            present={row['name'] for row in snapshot['classes']}
            needed={names.get(int(str(value),0)) for key,value in session.items() if key.endswith('Klass') and value and int(str(value),0)}
            missing=[name for name in needed if name and name.startswith('ru/rustme/') and name not in present]
            if missing:
                from auto_profile import LiveGraph
                from native_profile import ensure_schema
                graph=LiveGraph(snapshot,cache)
                try:
                    for name in missing:ensure_schema(graph,name)
                finally:graph.memory.close()
            try:return relocate(profile,snapshot,cache)
            except (ValueError,KeyError,TypeError) as error:
                print('Профиль '+path.name+' требует повторной проверки: '+str(error),flush=True)
                continue
        except (ValueError,KeyError,TypeError,OSError):
            # A discovery report or an outdated profile is not a bindable native profile.
            continue
    return None
