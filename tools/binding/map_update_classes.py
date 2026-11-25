import json,re,collections
from pathlib import Path
s=json.load(open('bin/FreeCum/Release/session.json',encoding='utf-8-sig'));datasets=[json.load(open(s['sourceDump']))['classes'],json.load(open(Path(Path('build/current-update-capture.txt').read_text().strip())/'offsets.json'))['classes']];idx=[{c['name']:c for c in a} for a in datasets];mapping={n:n for n in idx[0] if n in idx[1]};
def shape(c):
 result=[]
 for f in c['fields']:
  n=f['name'];t=f['type']
  if n.startswith('$rm$number$'):
   if n.endswith('h'):continue
   t='NUMBER'
  elif f['access']&0x1000:continue
  else:t=re.sub(r'Lrustme/[^;]+;','L?;',t)
  result.append((n,t,f['access']&8))
 return tuple(sorted(result))
rev=collections.defaultdict(list)
for n,c in idx[1].items():rev[shape(c)].append(n)
for n,c in idx[0].items():
 cand=rev[shape(c)]
 if len(cand)==1 and shape(c):mapping[n]=cand[0]
print('mapped',len(mapping),'obf',sum(n.startswith('rustme/') for n in mapping));Path('build/update-class-map.json').write_text(json.dumps(mapping,indent=2));
import sys;sys.path.insert(0,'tools/binding');from bind_current import ROLES
for k,v in ROLES.items():print(k,v,'->',mapping.get(v))
# propagate reference targets when uniquely named fields match
for _ in range(5):
 for old,new in list(mapping.items()):
  if old not in idx[0] or new not in idx[1]:continue
  a={f['name']:f for f in idx[0][old]['fields']};b={f['name']:f for f in idx[1][new]['fields']}
  for key in a.keys()&b.keys():
   x,y=a[key]['type'],b[key]['type'];m=re.fullmatch(r'(\[*)L(rustme/[^;]+);',x);n=re.fullmatch(r'(\[*)L(rustme/[^;]+);',y)
   if m and n and m[1]==n[1] and m[2] not in mapping:mapping[m[2]]=n[2]
Path('build/update-class-map.json').write_text(json.dumps(mapping,indent=2));print('after propagation');
for k,v in ROLES.items():print(k,'->',mapping.get(v))
