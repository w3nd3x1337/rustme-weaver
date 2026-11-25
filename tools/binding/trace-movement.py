import json,struct,time,importlib.util
from pathlib import Path
spec=importlib.util.spec_from_file_location('schema','tools/binding/schema_index.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
c=json.loads(Path('tools/binding/live-session.json').read_text(encoding='utf-8-sig'));mem=m.Memory(c['processId']);mem.validate_start(c['processStartUtcTicks'])
def u(a):return int.from_bytes(mem.read(a,4),'little')
def oop(a):return u(a)<<int(c['oopShift'])
mc=oop(mem.q(mem.q(int(c['minecraftKlass'],16)+0x70))+0x78);offsets=[16,24,32,40,64,80,88,96,104,120,128,144];rows=[]
try:
 for i in range(600):
  local=oop(mc+0x7c);rows.append({'t':time.monotonic(),'double':dict(zip(map(str,offsets),struct.unpack('<'+'d'*len(offsets),b''.join(mem.read(local+o,8) for o in offsets)))),'flags':list(mem.read(local+0xf8,23))});time.sleep(.05)
finally:mem.close()
p=Path('tools/binding/captures/20261120-200141-2040/movement-trace.json');p.write_text(json.dumps(rows),encoding='utf-8');print('Saved movement samples',len(rows))
