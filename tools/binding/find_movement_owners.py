"""Read-only constant-pool references to movement packets in the current process."""
import json,struct,sys
from pathlib import Path
from current_layout import Layout
s=json.loads(Path('bin/FreeCum/Release/session.json').read_text(encoding='utf-8-sig'));l=Layout(s['sourceDump']);hits=[];scanned=0
try:
 packet=l.classes['ru/rustme/network/movement/MoveInputPacketData'];pool=l.memory.q(packet+0x168);n=l.number(pool+60,'<i');slots=l.memory.read(pool+72,n*8);tags=l.memory.read(l.memory.q(pool+8)+4,n)
 symbols=set()
 for i,tag in enumerate(tags):
  if tag!=3:continue
  ptr=struct.unpack_from('<Q',slots,i*8)[0]
  try:
   size=l.number(ptr+4,'<H')
   if 0<size<512:
    text=l.memory.read(ptr+6,size).decode(errors='replace')
    if text in ['ru/rustme/network/movement/MoveInputPacketData','fallDistance','preOnGround','postOnGround']:symbols.add(ptr)
  except Exception:pass
 print('Tracked movement symbols:',len(symbols),flush=True)
 for name,klass in l.classes.items():
  if not name.startswith(('rustme/','ru/rustme/')):continue
  try:
   cp=l.memory.q(klass+0x168);count=l.number(cp+60,'<i')
   if not 0<count<=65535:continue
   raw=l.memory.read(cp+72,count*8);matched=[i for i in range(count) if struct.unpack_from('<Q',raw,i*8)[0] in symbols];scanned+=1
   if matched:hits.append({'class':name,'pool':hex(cp),'symbolIndices':matched});print(name,matched,flush=True)
  except Exception:pass
finally:
 l.memory.close();Path('build/nofall-owner-references.json').write_text(json.dumps({'scanned':scanned,'hits':hits},indent=2));print('Scanned:',scanned,'matching owners:',len(hits))
