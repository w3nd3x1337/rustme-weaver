exec(open('tools/binding/inspect_update_mc.py',encoding='utf-8-sig').read().split('rows=[]')[0])
from collections import deque
queue=deque();seen=set();found=[]
for name,cl in l.schemas.items():
 if not name.startswith('rustme/'):continue
 try:mirror=l.memory.q(l.memory.q(l.classes[name]+0x70))
 except ValueError:continue
 for f in cl['fields']:
  if f['access']&8 and f['type'].startswith('L'):
   try:
    o=l.number(mirror+f['offset'])<<3
    if o:queue.append((o,[(name,f['name'])],0))
   except ValueError:pass
while queue and len(seen)<300000:
 o,path,depth=queue.popleft()
 if o in seen:continue
 seen.add(o)
 try:
  name=l.name(o)
  if name in ('java/util/HashMap','java/util/LinkedHashMap','java/util/concurrent/ConcurrentHashMap'):
   tab=l.ref(o,'table');size=l.number(tab+12);hits=0
   for i in range(min(size,16384)):
    node=l.number(tab+16+i*4)<<3
    if not node:continue
    try:
     value=l.ref(node,'val' if name=='java/util/concurrent/ConcurrentHashMap' else 'value')
     if l.name(value)=='rustme/47211483206421':hits+=1
     elif depth<6 and l.name(value).startswith('rustme/'):queue.append((value,path+[(name,'map-value')],depth+1))
    except ValueError:pass
   if hits:print('CACHE',path,hex(o),'hits',hits,flush=True);found.append({'path':path,'address':hex(o),'hits':hits})
   continue
  if depth>=6:continue
  if not name.startswith(('rustme/','com/github/benmanes/','kotlin/SynchronizedLazyImpl','java/util/Collections$','it/unimi/dsi/')):continue
  for n,v in refs(o):queue.append((v,path+[(name,n)],depth+1))
 except ValueError:pass
Path('build/sprite-cache-roots.json').write_text(json.dumps(found,indent=2));print('visited',len(seen));l.memory.close()

