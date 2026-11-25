exec(open('tools/binding/inspect_world_current.py',encoding='utf-8-sig').read().split('result=[]')[0]+'result=[]')
from collections import deque
q=deque([(mc,[],0)]);seen=set();rows=[]
while q and len(seen)<6000:
 o,path,depth=q.popleft()
 if o in seen:continue
 seen.add(o);name=l.name(o)
 for f in l.fields(name):
  if f['access']&8 or f['type'] not in ('Z','F','D'):continue
  try:
   value=l.scalar(o,f['name'],{'Z':'<B','F':'<f','D':'<d'}[f['type']]);rows.append({'path':path+[f['name']],'class':name,'type':f['type'],'value':value})
  except ValueError:pass
 if depth>=4:continue
 for n,v in refs(o):
  if l.name(v).startswith('rustme/') and n not in ('finally','case','abstract') or n.startswith('$rm$refs$'):q.append((v,path+[n],depth+1))
open('build/ads-state.json','w').write(json.dumps(rows,indent=2));print('captured',len(rows),'fields from',len(seen),'objects');l.memory.close()
