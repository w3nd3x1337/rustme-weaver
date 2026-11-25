"""Read only the weapon model loader caches and their model ownership data."""
import json,struct
from pathlib import Path
from current_layout import Layout
session=json.loads(Path("bin/FreeCum/Release/session.json").read_text(encoding="utf-8-sig"));layout=Layout(session["sourceDump"])
def text(obj):
 if layout.name(obj)!="java/lang/String":return None
 coder=layout.number(obj+16,"<B");array=layout.number(obj+20)<<3;n=layout.number(array+12)
 if coder>1 or n>512:return None
 return layout.memory.read(array+16,n).decode("utf-16-le" if coder else "latin1") if n else ""
def entries(mp):
 if layout.name(mp) not in ("java/util/HashMap","java/util/LinkedHashMap"):return []
 table=layout.ref(mp,"table");rows=[]
 if not table:return rows
 n=layout.number(table+12)
 if n>16384:raise ValueError("Cache table too large")
 seen=set()
 for i in range(n):
  node=layout.number(table+16+i*4)<<3
  while node:
   if node in seen or len(seen)>8192:raise ValueError("Invalid cache chain")
   seen.add(node);key=layout.ref(node,"key");value=layout.ref(node,"value");label=text(key)
   if label is None:
    candidates=[]
    for off in (12,16,20,24,28,32):
     try:
      child=layout.number(key+off)<<3
      if child and layout.name(child)=="java/lang/String":
       label_value=text(child)
       if label_value:candidates.append(label_value)
     except (ValueError,UnicodeError):pass
    label=" | ".join(candidates) or None
   rows.append((label,value,layout.name(value) if value else "null"));node=layout.ref(node,"next")
 return rows
try:
 owner=layout.classes["rustme/68056245879075"];mirror=layout.memory.q(layout.memory.q(owner+0x70));out={}
 for name,offset in [("byte",112),("boolean",120),("break",124)]:
  mp=layout.number(mirror+offset)<<3;rows=[]
  for key,value,kind in entries(mp):
   row={"key":key,"type":kind,"address":hex(value)}
   if kind in ("java/util/HashMap","java/util/LinkedHashMap"):row["nested"]=[{"key":k,"type":t,"address":hex(v)} for k,v,t in entries(value)]
   rows.append(row)
  out[name]={"type":layout.name(mp),"size":len(rows),"entries":rows}
 Path("build/weapon-model-cache.json").write_text(json.dumps(out,ensure_ascii=False,indent=2),encoding="utf-8")
 for name,data in out.items():print(name,data["type"],data["size"],[(r["key"],r["type"]) for r in data["entries"]][:24])
finally:layout.memory.close()
