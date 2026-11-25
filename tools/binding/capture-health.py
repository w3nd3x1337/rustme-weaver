import json,struct,importlib.util
from pathlib import Path
cap=Path(Path('tools/binding/latest-hp-capture.txt').read_text().strip());cache=json.loads((cap/'fielddump-classes.json').read_text(encoding='utf-8-sig'));cs=dict(zip(cache['names'],[int(a,16) for a in cache['addresses']]));rev={v:k for k,v in cs.items()}
s=importlib.util.spec_from_file_location('schema','tools/binding/schema_index.py');m=importlib.util.module_from_spec(s);s.loader.exec_module(m);mem=m.Memory(cache['processId']);mem.validate_start(cache['processStartUtcTicks'])
def u(a):return int.from_bytes(mem.read(a,4),'little')
def oop(a):return u(a)<<3
def name(o):
 if not o:return "null"
 return rev.get(u(o+8)<<3,'?')
def text(o):
 b=oop(o+20);raw=mem.read(b+16,u(b+12)) if u(b+12) else b'';return raw.decode('utf-16-le' if mem.read(o+16,1)[0] else 'latin1')
def mirror(c):return mem.q(mem.q(cs[c]+0x70))
mc=oop(mirror('rustme/4645244408683')+0x78);local=oop(mc+0x7c);world=oop(mc+0xc8);ls=oop(world+0x6c);arr=oop(ls+20);rows=[]
for i in range(min(u(ls+16),1000)):
 try:
  ob=oop(arr+16+i*4);watcher=oop(ob+0x128);mp=oop(watcher+24);table=oop(mp+36);entries={}
  for j in range(min(u(table+12),2048)):
   node=oop(table+16+j*4)
   for _ in range(32):
    if not node:break
    key=oop(node+16);index=u(key+12);entry=oop(node+20);val=oop(entry+16);kind=name(val)
    value=struct.unpack('<f',mem.read(val+12,4))[0] if kind=='java/lang/Float' else u(val+12) if kind=='java/lang/Integer' else text(val) if kind=='java/lang/String' else None
    entries[str(index)]={'type':kind,'value':value}
    if kind=='rustme/578561936189':
     nbt_map=oop(val+12);keys=oop(nbt_map+0x28);values=oop(nbt_map+0x2c);nbt=[]
     for z in range(min(u(keys+12),4096)):
      nk=oop(keys+16+z*4)
      if not nk:continue
      nv=oop(values+16+z*4);nt=name(nv);display=text(oop(nv+12)) if nt=='rustme/1059359157803' else u(nv+12) if nt=='rustme/4308612245142' else None
      nbt.append({'key':text(nk),'type':nt,'value':display,'address':hex(nv)})
     entries[str(index)]['nbt']=nbt
    node=oop(node+24)
  row={'address':hex(ob),'local':ob==local,'class':name(ob),'metadata':entries}
  try:row['name']=text(oop(oop(ob+0x2c8)+20))
  except:pass
  try:
   info=oop(ob+0x2f8);row['networkInfo']={'type':name(info),'ints':{hex(o):u(info+o) for o in [12,40,44]}}
  except:pass
  rows.append(row)
 except (ValueError,OSError) as e:print("skipped",i,str(e))
state=oop(mirror('rustme/50984358581')+0x74);met=oop(state+0x3c)
print('list count',u(ls+16))
result={'processId':cache['processId'],'localMetabolism':{'health':u(met+12),'maxHealth':u(met+16)},'players':rows};(cap/'health-candidates.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8');print('local',result['localMetabolism'])
for row in rows:print(row.get('name'),row['local'],row['metadata'].get('7'),row.get('networkInfo'))
mem.close()
