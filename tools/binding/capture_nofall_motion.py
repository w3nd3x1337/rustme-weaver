"""Read-only local movement capture; validates current process identity each run."""
import sys,json,time,struct
from pathlib import Path
from current_layout import Layout
session=json.loads(Path('build/update-session.json').read_text(encoding='utf-8-sig'));layout=Layout(session['sourceDump'])
records=[];fields=[]
try:
 root=layout.classes['rustme/2711205798902'];mirror=layout.memory.q(layout.memory.q(root+0x70))
 def local():
  owner=layout.number(mirror+session['layoutRootStaticOffset'])<<3
  return layout.ref(layout.ref(owner,'assert'),'import')
 player=local()
 fields=[f for f in layout.fields(layout.name(player)) if not f['access']&8 and f['type'] in ['I','J','F','D','Z','B','S']]
 size=max(f['offset']+(8 if f['type'] in ['J','D'] else 4) for f in fields)
 end=time.monotonic()+35
 while time.monotonic()<end:
  try:
   obj=local();blob=layout.memory.read(obj,size);records.append({'time':time.monotonic(),'object':hex(obj),'bytes':blob.hex()})
  except Exception:pass
  time.sleep(.02)
finally:
 layout.memory.close();Path('build/nofall-motion.json').write_text(json.dumps({'fields':fields,'samples':records}),encoding='utf-8');print('Captured movement samples:',len(records),'fields:',len(fields))
