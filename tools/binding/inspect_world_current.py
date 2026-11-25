import sys,json,collections
sys.path.insert(0,'tools/binding')
from current_layout import Layout
s=json.load(open('bin/FreeCum/Release/session.json',encoding='utf-8-sig'));l=Layout(s['sourceDump'])
def refs(o):
 for f in l.fields(l.name(o)):
  if not f['access']&8 and f['type'].startswith(('L','[')):
   try:
    v=l.number(o+f['offset'])<<3
    if v:yield f['name'],v
   except ValueError:pass
root=l.classes['rustme/33226903832'];mirror=l.memory.q(l.memory.q(root+0x70));f=next(f for f in l.schemas['rustme/33226903832']['fields'] if f['name']=='else');mc=l.ref(l.number(mirror+f['offset'])<<3,'implements');world=l.ref(l.ref(mc,'$rm$refs$f7d2ee46'),'$r$f5e94089');result=[]
for field,obj in refs(world):
 candidates=[(field,obj)]
 if field.startswith('$rm$refs$'):candidates.extend((field+'.'+n,v) for n,v in refs(obj))
 for path,value in candidates:
  if l.name(value)=='java/util/ArrayList':
   arr=l.array_list(value); print('LIST',path,len(arr),collections.Counter(l.name(o) for o in arr if o));
   if len(arr)>5:
    for o in arr[:100]:
     result.append({'path':path,'address':hex(o),'type':l.name(o),'refs':[(n,hex(v),l.name(v)) for n,v in refs(o)]})
open('build/world-live.json','w').write(json.dumps(result,indent=2));l.memory.close()
