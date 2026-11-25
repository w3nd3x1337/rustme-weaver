"""Read-only search of class constant pools for weapon/model loader references."""
import json,struct
from pathlib import Path
from schema_index import Memory
cache=json.loads(Path(__file__).with_name("fielddump-classes.json").read_text(encoding="utf-8-sig"));classes=dict(zip(cache["names"],(int(v,16) for v in cache["addresses"])));memory=Memory(cache["processId"]);memory.validate_start(cache["processStartUtcTicks"])
symbols={};hits={}
try:
 for name,klass in classes.items():
  if not name.startswith(("rustme/","ru/rustme/")):continue
  try:
   pool=memory.q(klass+0x168);count=struct.unpack("<I",memory.read(pool+60,4))[0]
   if not 1<count<65536:continue
   slots=memory.read(pool+72,count*8);tags=memory.read(memory.q(pool+8)+4,count)
   this_index=struct.unpack("<H",memory.read(klass+0x19a,2))[0];name_index=(struct.unpack_from("<Q",slots,this_index*8)[0]>>16)&65535;utf8_tag=tags[name_index]
   for index,tag in enumerate(tags):
    if tag!=utf8_tag:continue
    pointer=struct.unpack_from("<Q",slots,index*8)[0]
    if pointer not in symbols:
     try:
      size=struct.unpack("<H",memory.read(pointer+4,2))[0]
      value=memory.read(pointer+6,size).decode("utf-8") if 0<size<=512 else ""
      symbols[pointer]=value if any(needle in value.lower() for needle in ["gltf",".glb","models/weapons","запечена","запечено"]) else None
     except (ValueError,UnicodeError):symbols[pointer]=None
    if symbols[pointer]:hits.setdefault(name,set()).add(symbols[pointer])
  except ValueError:continue
 memory.validate_start(cache["processStartUtcTicks"])
finally:memory.close()
rows={name:sorted(values) for name,values in hits.items()};Path("build/weapon-renderer-candidates.json").write_text(json.dumps(rows,ensure_ascii=False,indent=2),encoding="utf-8")
print(json.dumps({"processId":cache["processId"],"matchedClasses":len(rows),"uniqueSymbols":len(symbols)},ensure_ascii=False))
for name,values in rows.items():print(name,repr(values)[:800])
