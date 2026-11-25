exec(open('tools/binding/inspect_update_mc.py',encoding='utf-8-sig').read().split('rows=[]')[0])
r=l.ref(l.ref(mc,'$rm$refs$86a9c5ad'),'$r$d92b1513');found=[]
for field,mp in refs(r):
 if l.name(mp) not in ('java/util/HashMap','java/util/LinkedHashMap'):continue
 tab=l.ref(mp,'table')
 for i in range(l.number(tab+12)):
  node=l.number(tab+16+i*4)<<3
  while node:
   key=l.ref(node,'key');v=l.ref(node,'value')
   try:
    if l.name(key)=='java/lang/Class':
     k=l.memory.q(key+16);name=l.names.get(k)
     if name in ('rustme/10046403929962','rustme/74202028814710','rustme/4266993021'):
      row={'entityType':name,'rendererType':l.name(v),'renderer':hex(v),'fields':[(n,l.name(c),hex(c)) for n,c in refs(v)]};found.append(row);print(row)
   except ValueError:pass
   node=l.ref(node,'next')
Path('build/player-renderer-bindings.json').write_text(json.dumps(found,indent=2));l.memory.close()
