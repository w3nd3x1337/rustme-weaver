import sys,json,re,argparse,subprocess
from datetime import datetime,timezone
from pathlib import Path
sys.path.insert(0,'tools/binding')
from current_layout import Layout
parser=argparse.ArgumentParser();parser.add_argument('--pid',type=int);parser.add_argument('--snapshot',type=Path);args=parser.parse_args()
if args.pid and not args.snapshot:
 subprocess.run(['tools/binding/FieldDump.exe','java/lang/Object','--pid',str(args.pid),'--refresh'],check=True,stdout=sys.stderr)
 capture=Path('tools/binding/captures')/('update-'+datetime.now(timezone.utc).strftime('%Y%m%d-%H%M%S')+'-'+str(args.pid))
 subprocess.run([sys.executable,'tools/binding/dump_live_offsets.py','--out',str(capture)],check=True,stdout=sys.stderr)
 args.snapshot=capture/'offsets.json'
snapshot=args.snapshot or Path(Path('build/current-update-capture.txt').read_text().strip())/'offsets.json';l=Layout(str(snapshot))
if args.pid and l.data['processId']!=args.pid:raise ValueError('Wrong process snapshot')
s={k:'0x0' for k in re.findall(r'number\("([^"]+)"\)',Path('src/client/game/game.cpp').read_text(encoding='utf-8-sig'))}
roles={'minecraftKlass':'rustme/5239366893720','entityBaseKlass':'rustme/3124251074','boundsKlass':'rustme/5803624260','renderManagerKlass':'rustme/502071738027380','cameraKlass':'rustme/3908027715','appKlass':'rustme/249290817171','guiScreenKlass':'rustme/52208405152598','worldBaseKlass':'rustme/659300098594','hitOwnerKlass':'rustme/55147013658','hitMarkerKlass':'rustme/64179681210','metabolismStateKlass':'rustme/484250650418','networkInfoKlass':'rustme/358953426354','layoutRootKlass':'rustme/2711205798902','layoutRootOwnerKlass':'rustme/1249955938471','keyBindingKlass':'rustme/57944511837','timerKlass':'rustme/818323298467762','itemStackKlass':'rustme/67328284297','nbtCompoundKlass':'rustme/5871119554','nbtMapKlass':'it/unimi/dsi/fastutil/objects/Object2ObjectOpenHashMap'}
from bind_current import ROLES
for key,name in ROLES.items():
 if not name.startswith('rustme/') and name in l.classes:roles[key]=name
for key,name in roles.items():s[key]=hex(l.classes[name])
s.update(processId=l.data['processId'],processStartUtcTicks=l.data['processStartUtcTicks'],klassBase='0x0',klassShift=3,oopShift=3,arrayListSize=16,arrayListData=20,layoutVersion=20261123,sourceDump=str(snapshot.resolve()))
root=l.schemas[roles['layoutRootKlass']];s['layoutRootStaticOffset']=next(f['offset'] for f in root['fields'] if f['name']=='assert' and f['access']&8)
# Bootstrap/packet schema streams can require VM symbol support from FieldDump.
for name in ('java/lang/Enum','ru/rustme/network/gun/FireProfilePacketData'):
 if name not in l.classes:continue
 output=subprocess.check_output(['tools/binding/FieldDump.exe','--pid',str(l.data['processId']),name,'--all'],text=True,encoding='utf-8',errors='replace')
 decoded=[]
 for line in output.splitlines():
  match=re.match(r'\s*(s)?\s+0x([0-9A-Fa-f]+)\s+(\S+)\s+([A-Za-z0-9_$]+)\s*$',line)
  if match:decoded.append({'name':match[4],'type':match[3],'offset':int(match[2],16),'access':8 if match[1] else 0})
 if decoded:l.schemas[name]={'klass':hex(l.classes[name]),'fields':decoded}
fire='rustme/2850013489176'
s['fireHolderKlass']=hex(l.classes[fire]);s['fireHolderKlassField']='abstract'
# Some protected/bootstrap field streams are omitted by the bulk schema reader.
# Decode only missing required classes with FieldDump and preserve the result.
for name in tuple(roles.values())+('rustme/46906857653',):
 if name not in l.classes or name in l.schemas:continue
 output=subprocess.check_output(['tools/binding/FieldDump.exe','--pid',str(l.data['processId']),name,'--all'],text=True,encoding='utf-8',errors='replace')
 decoded=[]
 for line in output.splitlines():
  match=re.match(r'\s*(s)?\s+0x([0-9A-Fa-f]+)\s+(\S+)\s+([A-Za-z0-9_$]+)\s*$',line)
  if match:decoded.append({'name':match[4],'type':match[3],'offset':int(match[2],16),'access':8 if match[1] else 0})
 if decoded:
  klass=l.classes[name];l.schemas[name]={'name':name,'klass':hex(klass),'superKlass':hex(l.memory.q(klass+0x50)),'fields':decoded}
l.data['classes']=[dict(value,name=name) for name,value in l.schemas.items()];snapshot.write_text(json.dumps(l.data,ensure_ascii=False),encoding='utf-8')
fields=[f"{int(c['klass'],16)},{f['offset']},{f['name']}" for c in l.schemas.values() for f in c['fields'] if re.fullmatch(r'[A-Za-z0-9_$]+',f['name'])]
aliases={
'rustme/1249955938471':{'implements':'assert'},
'rustme/5239366893720':{'double':'import','$rm$refs$f7d2ee46':'$rm$refs$86a9c5ad','$rm$refs$ac5992ee':'$rm$refs$cf873a61','finally':'long'},
'rustme/26686351716890':{'$r$681a09d5':'$r$89d49494'},
'rustme/249290817171':{'for':'float'},
'rustme/3124251074':{'$rm$refs$e5d0c951':'$rm$refs$2b7a73f','$rm$refs$b1199f0c':'$rm$refs$231cff4a'},
'rustme/942067930278604':{'$r$51204d8b':'$r$a52b4146'},
'rustme/25079273361':{'finally':'l','$rm$refs$7330a31':'$rm$refs$f051631c'},
'rustme/3312493004':{'$r$a942e25e':'$r$1d42a150'},
'rustme/659300098594':{'native':'null','new':'instanceof'},
'rustme/67328284297':{'assert':'abstract'},
'rustme/57944511837':{'byte':'case'},
'rustme/87527146467':{'assert':'boolean'},
'rustme/484250650418':{'else':'do'},
'rustme/3747129011':{'$r$5f3e61eb':'$r$d92b1513','$r$9cd81257':'$r$f12da59f','$r$20138055':'$r$d44d127d'},
'rustme/994836327291322':{'boolean':'assert'},
'rustme/64179681210':{'throws':'strictfp','c':'synchronized','throw':'q'},
'rustme/5808968160706':{'$r$ab2d4512':'$r$c3fcbe8f','$r$8abe2151':'$r$bead44ba'},
'rustme/52723258643':{'boolean':'byte'},
'rustme/7722766440':{'assert':'boolean'},

}
for name,rows in aliases.items():
 for old,new in rows.items():
  f=next((f for f in l.fields(name) if f['name']==new),None)
  if f is None:raise ValueError((name,new))
  fields.append(f"{l.classes[name]},{f['offset']},{old}")
# Validate identities and decoded geometry before publishing a session.
import struct,math
root_mirror=l.memory.q(l.memory.q(l.classes[roles['layoutRootKlass']]+0x70))
owner=l.number(root_mirror+s['layoutRootStaticOffset'])<<3
mc=l.ref(owner,'assert')
if l.name(owner)!=roles['layoutRootOwnerKlass'] or l.name(mc)!=roles['minecraftKlass']:raise ValueError('Client root mismatch')
local=l.ref(mc,'import');world=l.ref(l.ref(local,'$rm$refs$2b7a73f'),'$r$c3fcbe8f')
if local not in l.array_list(l.ref(world,'null')):raise ValueError('Local player/world mismatch')
box=l.ref(l.ref(local,'$rm$refs$231cff4a'),'$r$a52b4146')
if l.name(box)!=roles['boundsKlass']:raise ValueError('Bounds class mismatch')
values=[]
for index,rotation in zip(range(237,243),(58,61,35,42,19,34)):
 field=f'$rm$number${index}'
 raw=l.scalar(box,field,'<Q' if index in (240,242) else '<I')
 if index not in (240,242):raw|=l.scalar(box,field+'h','<I')<<32
 bits=((raw>>rotation)|(raw<<(64-rotation)))&((1<<64)-1)
 values.append(struct.unpack('<d',struct.pack('<Q',bits))[0])
if not all(math.isfinite(v) and abs(v)<10000000 for v in values) or not all(0<values[i+3]-values[i]<10 for i in range(3)):raise ValueError('Decoded player geometry invalid')
s['liveFields']=';'.join(fields);s['liveRefs']=';'.join(f"{int(c['klass'],16)},{f['offset']}" for c in l.schemas.values() for f in c['fields'] if not f['access']&8 and f['type'].startswith('L'))
l.memory.validate_start(s['processStartUtcTicks']);l.memory.close();Path('build/update-session.json').write_text(json.dumps(s,indent=2),encoding='utf-8');print('Prepared session',s['processId'],'aliases',sum(map(len,aliases.values())),file=sys.stderr)
subprocess.run([sys.executable,'tools/binding/export_update_icons.py','--session','build/update-session.json','--out','tools/binding/icons.txt'],check=True,stdout=sys.stderr)
print(json.dumps(s))
