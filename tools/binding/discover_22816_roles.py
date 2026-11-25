import json,struct
from pathlib import Path
from current_layout import Layout
l=Layout("tools/binding/captures/update-20261124-22816/offsets.json")
needles=[b"com/mojang/authlib/minecraft/MinecraftSessionService",b"java/net/Proxy",b"ru/rustme/network/damage/HitMarkerKind",b"models/backpack.glb",b"models/weapons/"]
rows={n.decode():[] for n in needles};symbols={}
try:
 for name,klass in l.classes.items():
  if not name.startswith(("rustme/","ru/rustme/ui/")):continue
  try:
   pool=l.memory.q(klass+l.memory.pool_offset);count=l.number(pool+60);tags=l.memory.read(l.memory.q(pool+8)+4,count);slots=l.memory.read(pool+72,count*8)
   for i,tag in enumerate(tags):
    if tag!=10:continue
    addr=struct.unpack_from("<Q",slots,i*8)[0]
    if addr not in symbols:
     n=l.number(addr+4,"<H");symbols[addr]=l.memory.read(addr+6,n) if 0<n<512 else b""
    text=symbols[addr]
    for needle in needles:
     if needle in text and name not in rows[needle.decode()]:rows[needle.decode()].append(name)
  except (ValueError,struct.error):pass
 Path("build/update22816-cp-roles.json").write_text(json.dumps(rows,indent=2),encoding="utf-8")
 print(json.dumps(rows,indent=2))
finally:l.memory.close()
