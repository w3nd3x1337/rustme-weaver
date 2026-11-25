exec(open('tools/binding/inspect_world_current.py',encoding='utf-8-sig').read().split('result=[]')[0]+'result=[]')
src=open('tools/binding/inspect_enemy_items.py',encoding='utf-8-sig').read();exec(src[src.index('def text('):src.index('try:\n    root')])
rows=[]
for o in l.array_list(l.ref(world,'new')):
 try:
  watcher=l.ref(l.ref(o,'$rm$refs$910f0f5c'),'$r$8abe2151');mp=l.ref(watcher,'boolean');table=l.ref(mp,'table');n=l.number(table+12);meta=[]
  for j in range(min(n,2048)):
   node=l.number(table+16+j*4)<<3
   for _ in range(32):
    if not node:break
    entry=l.ref(node,'value');children=[]
    for field,v in refs(entry):
     kind=l.name(v);item=tags(v) if kind=='rustme/85717129654' else text(v) if kind=='java/lang/String' else [(nn,l.name(vv)) for nn,vv in refs(v)] if kind.startswith('rustme/') else None
     children.append((field,kind,item,hex(v)))
    meta.append(children);node=l.ref(node,'next')
  rows.append({'type':l.name(o),'address':hex(o),'meta':meta})
 except ValueError as e:print('ERR',l.name(o),e)
open('build/world-metadata.json','w',encoding='utf-8').write(json.dumps(rows,indent=2,ensure_ascii=False));
for r in rows:
 interesting=[v for entry in r['meta'] for v in entry if v[1]=='rustme/85717129654' or v[1]=='rustme/7428347748589' or v[1]=='java/lang/String' and v[2]]
 if interesting:print(r['type'],r['address'],interesting)
l.memory.close()
