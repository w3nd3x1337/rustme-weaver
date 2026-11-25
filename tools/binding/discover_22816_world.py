import json,collections
from pathlib import Path
from current_layout import Layout
l=Layout('tools/binding/captures/update-20261124-22816/offsets.json');mc=0x5cb58f228
try:
 local=l.ref(mc,'MF');q=collections.deque([(local,'player',0)]);seen=set();nodes=[];found=[]
 while q and len(seen)<1200:
  o,path,depth=q.popleft()
  if o in seen or o==mc:continue
  seen.add(o);name=l.name(o);refs=[]
  for f in l.fields(name):
   if f['access']&8 or not f['type'].startswith(('L','[')):continue
   try:
    v=l.ref(o,f['name']);t=l.name(v) if v else '';refs.append((f['name'],t,hex(v)))
    if t.startswith('rustme/') and depth<3:q.append((v,path+'.'+f['name'],depth+1))
    elif t=='java/util/ArrayList':
     a=l.array_list(v)
     if local in a:
      row={'path':path,'class':name,'object':hex(o),'field':f['name'],'size':len(a),'types':dict(collections.Counter(l.name(x) for x in a if x))};found.append(row);print('WORLDLIST',row)
   except ValueError:pass
  nodes.append({'path':path,'class':name,'object':hex(o),'refs':refs})
 Path('build/update22816-player-graph.json').write_text(json.dumps(nodes,indent=2));Path('build/update22816-world-paths.json').write_text(json.dumps(found,indent=2));print('visited',len(seen))
finally:l.memory.close()
