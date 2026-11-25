"""Read-only check of the current timer interval."""
import json
from current_layout import Layout
from probe_layout_20261124 import CurrentBindings
from pathlib import Path
import struct
s=json.loads(Path('build/update24-readonly/session.json').read_text(encoding='utf-8-sig'));l=Layout(s['sourceDump']);b=CurrentBindings(l)
try:
 timer=l.ref(b.client(),'mK')
 if l.name(timer)!='rustme/670022071641078':raise ValueError('Timer type mismatch')
 box=l.ref(timer,'WJc')
 if l.name(box)!='java/lang/Integer':raise ValueError('Timer value type mismatch')
 raw=l.number(box+12);bits=((raw>>9)|(raw<<23))&0xffffffff
 ms=struct.unpack('<f',bits.to_bytes(4,'little'))[0]
 if not 1<=ms<=100:raise ValueError('Timer interval outside expected bounds')
 print(json.dumps({'milliseconds':ms,'ticksPerSecond':1000/ms,'multiplier':50/ms}))
finally:l.memory.close()
