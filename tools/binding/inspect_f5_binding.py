import json,sys,time,struct
from pathlib import Path
from current_layout import Layout
snapshot=Path(sys.argv[1]);layout=Layout(str(snapshot))
try:
 root=layout.classes["rustme/2711205798902"];mirror=layout.memory.q(layout.memory.q(root+0x70));f=next(f for f in layout.fields("rustme/2711205798902") if f["name"]=="assert" and f["access"]&8);mc=layout.ref(layout.number(mirror+f["offset"])<<3,"assert")
 app=layout.ref(layout.ref(mc,"$rm$refs$cf873a61"),"$r$89d49494");settings=layout.ref(app,"float");category=layout.ref(layout.ref(settings,"data"),"keybindingSettings");rows=[]
 for field in ("keyTogglePerspective","keyJump","keyInventory","keyChat","keySprint","keyForward"):
  node=layout.ref(category,field);temp=layout.scalar(node,"tempState","<B");key=layout.ref(node,"tempValue" if temp else "storedValue");raw=layout.scalar(key,"$rm$number$122","<I");code=((raw>>25)|(raw<<7))&0xffffffff;count=layout.scalar(key,"$rm$number$123","<I");rows.append({"name":field,"object":hex(key),"code":code,"rawCount":count,"pressed":layout.scalar(key,"case","<B")})
 Path("build/f5-bindings.json").write_text(json.dumps(rows,indent=2));print(json.dumps(rows))
finally:layout.memory.close()
