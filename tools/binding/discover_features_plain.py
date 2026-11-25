import json,collections
from pathlib import Path
from current_layout import Layout
l=Layout('tools/binding/captures/update-20261124-22816/offsets.json');mc=0x5cb58f228
try:
 before={r['field']:r['class'] for r in json.loads(Path('build/update22816-mc-refs.json').read_text())};changes=[]
 for f in l.fields(l.name(mc)):
  if f['access']&8 or not f['type'].startswith('L'):continue
  try:
   o=l.ref(mc,f['name']);t=l.name(o) if o else ''
   if t and before.get(f['name'])!=t:
    chain=[];n=t;seen=set()
    while n in l.schemas and n not in seen:
     seen.add(n);chain.append(n);n=l.names.get(int(l.schemas[n]['superKlass'],16),'')
    changes.append((f['name'],t,chain))
  except ValueError:pass
 print('MC CHANGES',changes)
 targets=['ru/rustme/settings/Settings','ru/rustme/network/metabolism/MetabolismStorage','ru/rustme/gun/action/input/GunControls'];found={t:[] for t in targets};q=collections.deque([(mc,'mc',0)]);seen=set();rows=[]
 while q and len(seen)<6000:
  o,path,d=q.popleft()
  if o in seen:continue
  seen.add(o);t=l.name(o)
  if t in targets:found[t].append((path,hex(o)));continue
  if d>=5 or t in ['rustme/846849238284861','rustme/311182416965','rustme/8696758401152']:continue
  for f in l.fields(t):
   if f['access']&8 or not f['type'].startswith('L'):continue
   try:
    x=l.ref(o,f['name']);n=l.name(x) if x else ''
    if n in targets or n.startswith(('rustme/','ru/rustme/ui/')):q.append((x,path+'.'+f['name'],d+1))
   except ValueError:pass
 print('FEATURES',found,'visited',len(seen));Path('build/update22816-feature-paths.json').write_text(json.dumps({'changes':changes,'targets':found},indent=2))
finally:l.memory.close()
