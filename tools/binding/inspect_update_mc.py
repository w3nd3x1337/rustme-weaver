import sys,json
from pathlib import Path
sys.path.insert(0,'tools/binding');from current_layout import Layout
snapshot=Path(Path('build/current-update-capture.txt').read_text().strip())/'offsets.json';l=Layout(str(snapshot));mc=int(json.load(open('build/new-mc-roots.json'))[0][-1],16)
def refs(o):
 for f in l.fields(l.name(o)):
  if not f['access']&8 and f['type'].startswith('L'):
   try:
    v=l.number(o+f['offset'])<<3
    if v:yield f['name'],v
   except ValueError:pass
rows=[]
for n,o in refs(mc):
 print(n,hex(o),l.name(o));rows.append((n,hex(o),l.name(o)))
 if n.startswith('$rm$refs$'):
  for f,v in refs(o):print(' ',f,hex(v),l.name(v));rows.append((n+'.'+f,hex(v),l.name(v)))
Path('build/new-mc-refs.json').write_text(json.dumps(rows,indent=2));l.memory.close()
