import argparse,json,collections
from pathlib import Path
from current_layout import Layout
p=argparse.ArgumentParser();p.add_argument('label');a=p.parse_args();l=Layout('tools/binding/captures/update-20261124-22816-world/offsets.json');mc=0x5cb58f228
try:
 local=l.ref(mc,'MF');world=l.ref(l.ref(local,'dmb'),'abstract');q=collections.deque([(local,'player',0)]);seen=set();rows=[]
 while q and len(seen)<1200:
  obj,path,depth=q.popleft()
  if obj in seen or obj in [mc,world]:continue
  seen.add(obj);name=l.name(obj)
  for f in l.fields(name):
   if f['access']&8:continue
   try:
    if f['type']=='Z':rows.append({'path':path,'class':name,'field':f['name'],'offset':f['offset'],'value':l.number(obj+f['offset'],'<B')})
    elif depth<3 and f['type'].startswith('L'):
     child=l.ref(obj,f['name']);kind=l.name(child) if child else ''
     if kind.startswith(('rustme/','ru/rustme/gun/')):q.append((child,path+'.'+f['name'],depth+1))
   except ValueError:pass
 Path('build/aim-plain-'+a.label+'.json').write_text(json.dumps(rows,indent=2));print('booleans',len(rows),'objects',len(seen))
finally:l.memory.close()
