import json,struct,time,importlib.util,ctypes
from pathlib import Path
spec=importlib.util.spec_from_file_location('schema','tools/binding/schema_index.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
c=json.loads(Path('tools/binding/live-session.json').read_text(encoding='utf-8-sig'));mem=m.Memory(c['processId']);mem.validate_start(c['processStartUtcTicks']);user=ctypes.WinDLL('user32');user.GetAsyncKeyState.argtypes=[ctypes.c_int];user.GetAsyncKeyState.restype=ctypes.c_short
u=lambda a:int.from_bytes(mem.read(a,4),'little');oop=lambda a:u(a)<<int(c['oopShift']);mc=oop(mem.q(mem.q(int(c['minecraftKlass'],16)+0x70))+0x78);rows=[]
try:
 for i in range(800):
  try:
   local=oop(mc+0x7c);box=oop(local+0x144);rows.append({'t':time.monotonic(),'keys':{k:bool(user.GetAsyncKeyState(v)&0x8000) for k,v in [('W',87),('S',83),('jump',32),('sneak',341),('shift',16)]},'screen':hex(oop(mc+0x98)),'velocity':[struct.unpack('<d',mem.read(local+o,8))[0] for o in [0x40,0x18,0x58]],'bounds':struct.unpack('<6d',mem.read(box+16,48)),'flags':list(mem.read(local+0xf8,23))})
  except ValueError:pass
  time.sleep(.05)
finally:mem.close()
p=Path('tools/binding/captures/20261120-200141-2040/spider-wall-trace.json');p.write_text(json.dumps(rows),encoding='utf-8');print('Saved',len(rows),'samples')
