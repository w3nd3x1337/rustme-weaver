import json,collections
from pathlib import Path
from current_layout import Layout
from probe_layout_20261124 import CurrentBindings
l=Layout("tools/binding/captures/update-20261124-22816/offsets.json");b=CurrentBindings(l)
try:
 mc=0x5cb58f228;q=collections.deque([(mc,'mc',0)]);seen=set();found=[]
 while q and len(seen)<10000:
  o,path,depth=q.popleft()
  if o in seen:continue
  seen.add(o);t=l.name(o)
  if t=='rustme/1983485270328':found.append((path,hex(o)));continue
  if depth>=8 or t in ['rustme/846849238284861','rustme/311182416965','rustme/8696758401152']:continue
  try:
   for f in l.fields(t):
    if f['access']&8 or not f['type'].startswith(('L','[')):continue
    try:
     v=l.ref(o,f['name']);n=l.name(v) if v else ''
     if n.startswith(('rustme/','ru/rustme/ui/')):q.append((v,path+'.'+f['name'],depth+1))
     elif n=='java/util/ArrayList':
      a=l.array_list(v)
      if len(a)<=128:
       for i,x in enumerate(a):
        if x and l.name(x).startswith(('rustme/','ru/rustme/ui/')):q.append((x,path+'.'+f['name']+'['+str(i)+']',depth+1))
    except ValueError:pass
  except ValueError:pass
 print('visited',len(seen),'found',found)
 Path('build/update22816-hit-paths.json').write_text(json.dumps(found,indent=2),encoding='utf-8')
finally:l.memory.close()
