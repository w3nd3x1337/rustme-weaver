import argparse,json,struct,re,importlib.util
from pathlib import Path
parser=argparse.ArgumentParser();parser.add_argument('nickname');parser.add_argument('--hp',type=float);parser.add_argument('--max-hp',type=float,default=100);parser.add_argument('--depth',type=int,default=2);parser.add_argument('--label');args=parser.parse_args()
cap=Path(Path('tools/binding/latest-hp-capture.txt').read_text().strip());cache=json.loads((cap/'fielddump-classes.json').read_text(encoding='utf-8-sig'));cs=dict(zip(cache['names'],[int(x,16) for x in cache['addresses']]));rev={v:k for k,v in cs.items()}
spec=importlib.util.spec_from_file_location('schema','tools/binding/schema_index.py');module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module);memory=module.Memory(cache['processId']);memory.validate_start(cache['processStartUtcTicks'])
u=lambda a:int.from_bytes(memory.read(a,4),'little');oop=lambda a:u(a)<<3
schemas={c['name']:c['fields'] for c in json.loads((cap/'rustme-schema-index.json').read_text())['classes']}
for file in ['player-fields.txt','health-entry-schema.txt']:
 data=(cap/file).read_text(encoding='utf-8-sig')
 for block in re.split(r'^=== ',data,flags=re.M)[1:]:
  name=block.split()[0];fields=[]
  for match in re.finditer(r'^\s+(0x[0-9A-Fa-f]+)\s+(\S+)\s+(\S+)',block,flags=re.M):
   off,typ,n=match.groups()
   if typ[0] in 'BCDFIJSZL[':fields.append({'name':n,'type':typ,'offset':int(off,16),'access':0})
  if fields:schemas[name]=fields

def text(o):
 b=oop(o+20);n=u(b+12)
 if n>4096:raise ValueError('string bounds')
 raw=memory.read(b+16,n) if n else b'';return raw.decode('utf-16-le' if memory.read(o+16,1)[0] else 'latin1')
def fields_for(k):
 result=[]
 for _ in range(16):
  if not k:break
  name=rev.get(k)
  if name not in schemas:
   entry=module.schema(memory,k,65536);schemas[name]=entry['fields'] if entry else []
  result.extend((name,f) for f in schemas[name] if not f['access']&8);k=memory.q(k+0x50)
 return result
try:
 mc=oop(memory.q(memory.q(cs['rustme/4645244408683']+0x70))+0x78);world=oop(mc+0xc8);ls=oop(world+0x6c);arr=oop(ls+20);target=0
 for i in range(min(u(ls+16),8192)):
  obj=oop(arr+16+i*4)
  try:
   if text(oop(oop(obj+0x2c8)+20)).casefold()==args.nickname.casefold():target=obj;break
  except ValueError:pass
 if not target:raise ValueError('Requested player is not loaded')
 queue=[('entity',target,0)];seen=set();values=[];objects=[];errors=[]
 while queue and len(seen)<512:
  path,obj,depth=queue.pop(0)
  if not obj or obj in seen:continue
  seen.add(obj)
  try:
   k=u(obj+8)<<3;kind=rev.get(k)
   if not kind:continue
   objects.append({'path':path,'class':kind,'address':hex(obj)})
   for owner,f in fields_for(k):
    typ=f['type'];at=obj+f['offset'];key=path+'/'+hex(f['offset']);row={'path':key,'owner':owner,'field':f['name'],'type':typ}
    try:
     if typ in ['I','F','D','J','Z','B','S']:
      fmt={'I':'i','F':'f','D':'d','J':'q','Z':'B','B':'b','S':'h'}[typ];row['value']=struct.unpack('<'+fmt,memory.read(at,struct.calcsize(fmt)))[0];values.append(row)
     elif typ.startswith('L'):
      ref=oop(at)
      if not ref:continue
      refkind=rev.get(u(ref+8)<<3,'?')
      if refkind=='java/lang/String':row['value']=text(ref);values.append(row)
      elif depth<min(args.depth,4) and refkind.startswith(('rustme/','ru/rustme/')) and ref not in [world,mc]:queue.append((key,ref,depth+1))
    except (ValueError,OSError) as e:errors.append({'path':key,'error':str(e)})
  except (ValueError,OSError):continue
 result={'nickname':args.nickname,'reportedHealth':args.hp,'reportedMaxHealth':args.max_hp,'processId':cache['processId'],'processStartUtcTicks':cache['processStartUtcTicks'],'entity':hex(target),'objects':objects,'values':values,'errors':errors}
 output=cap/(args.nickname+'-'+(args.label or ('hp-'+str(args.hp).replace('.','_')))+'.json');output.write_text(json.dumps(result,ensure_ascii=False,indent=2,allow_nan=False),encoding='utf-8');print('Saved',output,'objects',len(objects),'values',len(values))
finally:memory.close()
