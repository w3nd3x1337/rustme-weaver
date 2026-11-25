import json,importlib.util,struct
from pathlib import Path
cache=json.loads(Path('tools/binding/fielddump-classes.json').read_text(encoding='utf-8-sig'));cs=dict(zip(cache['names'],[int(x,16) for x in cache['addresses']]));rev={v:k for k,v in cs.items()};spec=importlib.util.spec_from_file_location('m','tools/binding/schema_index.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);mem=m.Memory(cache['processId']);mem.validate_start(cache['processStartUtcTicks']);u=lambda a:int.from_bytes(mem.read(a,4),'little');oop=lambda a:u(a)<<3;name=lambda a:rev.get(u(a+8)<<3,'?');mc=oop(mem.q(mem.q(cs['rustme/53841568683143']+0x70))+0x70);print('MC',hex(mc))
for off in range(0x68,0x164,4):
 try:
  obj=oop(mc+off);n=name(obj)
  if n.startswith('rustme/'):
   chain=[];k=cs[n]
   for _ in range(7):
    chain.append(rev.get(k));k=mem.q(k+0x50)
    if not k:break
   print(hex(off),hex(obj),n,chain)
 except:pass
mem.close()
