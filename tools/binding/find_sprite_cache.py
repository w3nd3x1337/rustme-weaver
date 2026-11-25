exec(open('tools/binding/inspect_update_mc.py',encoding='utf-8-sig').read().split('rows=[]')[0])
found=[]
for name,cl in l.schemas.items():
 if not name.startswith('rustme/'):continue
 for f in cl['fields']:
  if not f['access']&8 or f['type'] not in ('Ljava/util/Map;','Ljava/util/HashMap;','Ljava/util/concurrent/ConcurrentHashMap;'):continue
  try:
   mirror=l.memory.q(l.memory.q(l.classes[name]+0x70));mp=l.number(mirror+f['offset'])<<3
   if not mp:continue
   tab=l.ref(mp,'table');size=l.number(tab+12);hits=0;kinds={}
   for i in range(min(size,8192)):
    node=l.number(tab+16+i*4)<<3
    if not node:continue
    k=l.ref(node,'key');v=l.ref(node,'val' if l.name(node)=='java/util/concurrent/ConcurrentHashMap$Node' else 'value');kn,vn=l.name(k),l.name(v);kinds[(kn,vn)]=kinds.get((kn,vn),0)+1
    if vn=='rustme/47211483206421':hits+=1
   if hits:found.append((name,f['name'],hex(mp),hits));print('SPRITE CACHE',found[-1],flush=True)
  except ValueError:pass
Path('build/sprite-cache-roots.json').write_text(json.dumps(found));l.memory.close()
