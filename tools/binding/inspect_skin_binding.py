import json
from pathlib import Path
from current_layout import Layout
session=json.loads(Path("bin/FreeCum/Release/session.json").read_text(encoding="utf-8-sig"));l=Layout(session["sourceDump"])
def refs(o):
 for f in l.fields(l.name(o)):
  if not f["access"]&8 and f["type"].startswith("L"):
   v=l.number(o+f["offset"])<<3
   if v:yield f["name"],v

def text(o):
 if l.name(o)!="java/lang/String":return None
 coder=l.number(o+16,"<B");a=l.number(o+20)<<3;n=l.number(a+12)
 if n>512 or coder>1:return None
 return l.memory.read(a+16,n).decode("utf-16-le" if coder else "latin1")

def tags(stack):
 candidates=[]
 for _,v in refs(stack):
  if l.name(v)=="rustme/5871119554":candidates.append(v)
  for _,child in refs(v):
   if l.name(child)=="rustme/5871119554":candidates.append(child)
 out=[]
 for c in set(candidates):
  mp=l.ref(c,"boolean");
  if l.name(mp)!="it/unimi/dsi/fastutil/objects/Object2ObjectOpenHashMap":mp=l.ref(mp,"boolean")
  keys=l.ref(mp,"key");values=l.ref(mp,"value");n=l.number(keys+12)
  if n>4096:raise ValueError("Too many tags")
  for i in range(n):
   k=l.number(keys+16+i*4)<<3;v=l.number(values+16+i*4)<<3
   if not k or not v:continue
   children=[]
   for field,child in refs(v):
    if l.name(child)=="java/lang/String":children.append((field,text(child)))
   out.append({"key":text(k),"type":l.name(v),"strings":children,"scalarFields":[(f["name"],f["type"],hex(l.number(v+f["offset"]))) for f in l.fields(l.name(v)) if not f["access"]&8 and f["type"] in ("I","F")]})
 return out
try:
 root=l.classes["rustme/2711205798902"];mirror=l.memory.q(l.memory.q(root+0x70));f=next(f for f in l.fields("rustme/2711205798902") if f["name"]=="assert" and f["access"]&8);mc=l.ref(l.number(mirror+f["offset"])<<3,"assert");local=l.ref(mc,"import");world=l.ref(l.ref(local,"$rm$refs$2b7a73f"),"$r$c3fcbe8f")
 rows=[]
 for player in l.array_list(l.ref(world,"null")):
  owner=l.ref(player,"$rm$refs$f051631c");stack=l.ref(owner,"$r$1d42a150")
  if stack:
   try:rows.append({"local":player==local,"stack":hex(stack),"tags":tags(stack)})
   except (ValueError,KeyError) as e:rows.append({"error":str(e)})
 Path("build/skin-live-bindings.json").write_text(json.dumps(rows,ensure_ascii=False,indent=2),encoding="utf-8");print(json.dumps(rows,ensure_ascii=False))
finally:l.memory.close()

