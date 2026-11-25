"""Bind the current plain-value Rustme build after validating live identities."""
import argparse,json,re,subprocess
from pathlib import Path
from current_layout import Layout
from bind_current import ROLES as STANDARD_ROLES

ROLES={
 'minecraftKlass':'rustme/3986073563','entityBaseKlass':'rustme/81452991285131',
 'layoutRootKlass':'rustme/127139326380','layoutRootOwnerKlass':'rustme/931601155848',
 'worldBaseKlass':'rustme/846849238284861','boundsKlass':'rustme/1525809773',
 'renderManagerKlass':'rustme/2990430905608','cameraKlass':'rustme/650699671548',
 'itemStackKlass':'rustme/1276972285390','nbtCompoundKlass':'rustme/3890736065',
 'nbtStringKlass':'rustme/4292914292','skinLoaderKlass':'rustme/986020026456',
 'fireHolderKlass':'rustme/5626587025','hitOwnerKlass':'rustme/1983485270328',
 'hitMarkerKlass':'rustme/314475347143','timerKlass':'rustme/80857036675490',
 'boxedIntegerKlass':'java/lang/Integer','boxedLongKlass':'java/lang/Long',
 'guiScreenKlass':'rustme/77818959256968','guiContainerKlass':'rustme/2363715648',
 'chatKlass':'rustme/6253049618737','keyBindingKlass':'net/minecraft/client/settings/KeyBinding',
}
def mirror(l,name):
 k=l.classes[name];m=l.memory.q(l.memory.q(k+0xf8))
 if l.memory.q(m+16)!=k:raise ValueError('Class mirror mismatch: '+name)
 return m

def main():
 p=argparse.ArgumentParser();p.add_argument('--snapshot',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--print-session',action='store_true');a=p.parse_args();l=Layout(a.snapshot)
 try:
  if l.memory.pool_offset!=0x128:raise ValueError('Unexpected JVM layout')
  for role,name in ROLES.items():
   if name not in l.classes and role!='chatKlass':raise ValueError('Missing required role: '+role)
  root=l.schemas[ROLES['layoutRootKlass']];rf=next(f for f in root['fields'] if f['name']=='qsc' and f['access']&8)
  owner=l.number(mirror(l,ROLES['layoutRootKlass'])+rf['offset'])<<3
  if l.name(owner)!=ROLES['layoutRootOwnerKlass']:raise ValueError('Client owner mismatch')
  mc=l.ref(owner,'yV')
  if l.name(mc)!=ROLES['minecraftKlass']:raise ValueError('Client identity mismatch')
  local=l.ref(mc,'MF');world=l.ref(l.ref(local,'dmb'),'abstract')
  if l.name(world)!=ROLES['worldBaseKlass']:raise ValueError('World mismatch')
  players=l.array_list(l.ref(world,'Cmc'))
  if local not in players:raise ValueError('Local player missing from world')
  rows=[]
  for obj in players:
   for attempt in range(5):
    box=l.ref(l.ref(obj,'dmb'),'char')
    if l.name(box)!=ROLES['boundsKlass']:raise ValueError('Bounds type mismatch')
    b=[l.scalar(box,f,'<d') for f in ['assert','boolean','abstract','byte','case','break']]
    if l.ref(l.ref(obj,'dmb'),'char')==box:break
   else:raise ValueError('Bounds changed repeatedly')
   import math
   if not all(math.isfinite(v) and abs(v)<10000000 for v in b) or not all(0<b[i+3]-b[i]<4 for i in range(3)):raise ValueError('Invalid decoded player bounds')
   rows.append({'object':hex(obj),'local':obj==local,'bounds':b})
  renderer=l.ref(l.ref(mc,'KF'),'short')
  if l.name(renderer)!=ROLES['renderManagerKlass']:raise ValueError('Renderer mismatch')
  profile='ru/rustme/network/gun/FireProfilePacketData'
  out=subprocess.check_output(['tools/binding/FieldDump.exe',profile,'--pid',str(l.data['processId']),'--all'],text=True,encoding='utf-8',errors='replace')
  fs=[]
  for line in out.splitlines():
   m=re.match(r'\s*(s)?\s+0x([0-9A-Fa-f]+)\s+(\S+)\s+([A-Za-z0-9_$]+)\s*$',line)
   if m:fs.append({'name':m[4],'type':m[3],'offset':int(m[2],16),'access':8 if m[1] else 0})
  required={'hipPitchModifier','hipYawModifier','hipKick','adsPitchModifier','adsYawModifier','adsKick'}
  if not required<={f['name'] for f in fs if f['type']=='F'}:raise ValueError('Missing fire profile fields')
  l.schemas[profile]={'name':profile,'klass':hex(l.classes[profile]),'superKlass':hex(l.memory.q(l.classes[profile]+0xa0)),'fields':fs}
  source=Path('src/client/game/game.cpp').read_text(encoding='utf-8-sig');s={key:'0x0' for key in re.findall(r'number\("([^"\n]+)"\)',source)}
  for key,name in STANDARD_ROLES.items():
   if not name.startswith('rustme/') and name in l.classes:s[key]=hex(l.classes[name])
  for key,name in ROLES.items():s[key]=hex(l.classes.get(name,0))
  s.update(processId=l.data['processId'],processStartUtcTicks=l.data['processStartUtcTicks'],klassBase='0x0',klassShift=3,oopShift=3,arrayListSize=16,arrayListData=20,layoutVersion='20261124r2',layoutRootStaticOffset=rf['offset'],fireHolderKlassField='fzc',sourceDump=str(a.snapshot.resolve()),migrationStatus='plain-value-core-staging',runtimeReady=False)
  s['liveFields']=';'.join(f"{int(c['klass'],16)},{f['offset']},{f['name']}" for c in l.schemas.values() for f in c['fields'] if re.fullmatch('[A-Za-z0-9_$]+',f['name']))
  s['liveRefs']=';'.join(f"{int(c['klass'],16)},{f['offset']}" for c in l.schemas.values() for f in c['fields'] if not f['access']&8 and f['type'].startswith(('L','[')))
  l.memory.validate_start(l.data['processStartUtcTicks']);a.out.mkdir(parents=True,exist_ok=True)
  (a.out/'session.json').write_text(json.dumps(s,indent=2),encoding='utf-8')
  (a.out/'validation.json').write_text(json.dumps({'processId':s['processId'],'players':rows,'renderer':hex(renderer)},indent=2),encoding='utf-8')
  print(json.dumps(s) if a.print_session else json.dumps({'processId':s['processId'],'validatedPlayers':len(rows),'layout':s['layoutVersion'],'out':str(a.out)}))
 finally:l.memory.close()
if __name__=='__main__':main()
