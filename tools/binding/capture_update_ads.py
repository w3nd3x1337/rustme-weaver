exec(open('tools/binding/inspect_update_mc.py',encoding='utf-8-sig').read().split('rows=[]')[0])
from collections import deque
q=deque([(mc,[],0)]);seen=set();rows=[]
while q and len(seen)<4000:
 o,path,depth=q.popleft()
 if o in seen:continue
 seen.add(o)
 for f in l.fields(l.name(o)):
  if f['access']&8 or f['type'] not in ('Z','F'):continue
  try:rows.append({'path':path+[f['name']],'class':l.name(o),'type':f['type'],'value':l.scalar(o,f['name'],'<B' if f['type']=='Z' else '<f')})
  except ValueError:pass
 if depth>=4:continue
 for n,v in refs(o):
  if l.name(v).startswith('rustme/'):q.append((v,path+[n],depth+1))
Path('build/update-ads-aiming.json').write_text(json.dumps(rows));print('captured',len(rows));l.memory.close()
