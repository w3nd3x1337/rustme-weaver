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
            'autoItemTagStringPath':'nbtStringKlass'}
    for key,role in starts.items():
        if not session.get(key):continue
        owner=role_name(role);steps=[]
        if role=='entityBaseKlass':owner=old[int(profile['session']['autoLocalPath'].split(';')[-1].split(',')[1])]
        for step in session[key].split(';'):
            value,target=step.split(',');target=int(target)
            # Fields can be inherited from the base entity class.
            while not any(f['offset']==int(value) and not f['access']&8 for f in before[owner]['fields']):
                parent=int(before[owner]['superKlass'],16)
                if parent not in old:raise ValueError('Missing path field '+key+': '+owner+'+'+value)
                owner=old[parent]
            steps.append(str(offset(owner,value))+','+str(int(address(target),16)))
            owner=old[target]
        session[key]=';'.join(steps)
    for key,role in [('layoutRootStaticOffset','layoutRootKlass'),('autoPlayersField','worldBaseKlass'),
                     ('autoTimerField','timerKlass'),('autoScreenOffset','minecraftKlass')]:
        if session.get(key):session[key]=offset(role_name(role),session[key],key=='layoutRootStaticOffset')
    for key,role in [('autoBoundsOffsets','boundsKlass'),('autoOriginOffsets','renderManagerKlass'),('autoCameraSlots','cameraKlass')]:
        session[key]=','.join(str(offset(role_name(role),value,key=='autoCameraSlots')) for value in session[key].split(','))
    for key in list(session):
        if key.endswith('Klass'):session[key]=address(session[key])
    # Heap object addresses are never portable across launches or collections.
    session['autoHitMarkerObject']='0x0'
    session['processId']=cache['processId'];session['processStartUtcTicks']=cache['processStartUtcTicks']
    session['liveFields']=';'.join(f"{int(c['klass'],16)},{f['offset']},{f['name']}" for c in snapshot['classes'] for f in c['fields'] if re.fullmatch(r'[A-Za-z0-9_$]+',f['name']))
    session['liveRefs']=';'.join(f"{int(c['klass'],16)},{f['offset']}" for c in snapshot['classes'] for f in c['fields'] if not f['access']&8 and f['type'].startswith(('L','[')))
    session['migrationStatus']='validated-native-core'
    session['validatedFeatures']=['camera','player-bounds','player-names','settings','metabolism']
    session['unvalidatedFeatures']=['held-items','projectile-profile','no-recoil','world-time','auto-sprint','fast-loot','fast-shoot','skins','hit-feedback']
    return session


def bind_profile(snapshot,cache,folder):
    required=['minecraftKlass','entityBaseKlass','boundsKlass','renderManagerKlass','layoutRootKlass','layoutRootOwnerKlass']
    for path in sorted(Path(folder).glob('*.json')):
        try:
            profile=json.loads(path.read_text(encoding='utf-8-sig'))
            if not isinstance(profile,dict):continue
            classes=profile.get('classes');session=profile.get('session')
            if not isinstance(classes,dict) or not isinstance(session,dict):continue
            if not all(session.get(key) for key in required):continue
            names={int(k):v for k,v in classes.items()}
            if not all(names.get(int(session[key],0)) in cache['names'] for key in required):continue
            return relocate(profile,snapshot,cache)
        except (ValueError,KeyError,TypeError,OSError):
            # A discovery report or an outdated profile is not a bindable native profile.
            continue
    return None
