"""Read exported JVM diagnostic metadata; never call native code or write memory."""
import json,struct
from pathlib import Path
from schema_index import Memory
cache=json.loads(Path(__file__).with_name("fielddump-classes.json").read_text(encoding="utf-8-sig"));module=json.loads(Path("build/jvm-module.json").read_text(encoding="utf-8-sig"));m=Memory(cache["processId"]);m.validate_start(cache["processStartUtcTicks"]);base=module["base"]
def u32(a):return struct.unpack("<I",m.read(a,4))[0]
def string(a,limit=256):
 if not a:return None
 data=m.read(a,limit);return data.split(b"\0",1)[0].decode("utf-8",errors="replace")
try:
 nt=base+u32(base+0x3c)
 if m.read(nt,4)!=b"PE\0\0":raise ValueError("Invalid JVM image")
 export=base+u32(nt+24+112);n=u32(export+24);funcs=base+u32(export+28);names=base+u32(export+32);ordinals=base+u32(export+36);exports={}
 if n>20000:raise ValueError("Invalid export table")
 for i in range(n):
  name=string(base+u32(names+i*4))
  if name.startswith("gHotSpot") or name=="JNI_GetCreatedJavaVMs":
   ordinal=struct.unpack("<H",m.read(ordinals+i*2,2))[0];exports[name]=base+u32(funcs+ordinal*4)
 out={"processId":cache["processId"],"exports":{k:hex(v) for k,v in exports.items()},"fields":[]}
 def scalar(name):return m.q(exports[name])
 if "gHotSpotVMStructs" in exports:
  table=scalar("gHotSpotVMStructs");stride=scalar("gHotSpotVMStructEntryArrayStride");offsets={k:scalar("gHotSpotVMStructEntry"+k+"Offset") for k in ["TypeName","FieldName","TypeString","IsStatic","Offset","Address"]}
  if not table or not 24<=stride<=128:raise ValueError("Diagnostic structure table unavailable")
  for i in range(20000):
   entry=table+i*stride;type_pointer=m.q(entry+offsets["TypeName"])
   if not type_pointer:break
   name=string(type_pointer)
   if name not in ("JavaThread","Thread","ThreadsSMRSupport","ThreadsList","OSThread"):continue
   row={"type":name,"field":string(m.q(entry+offsets["FieldName"])),"valueType":string(m.q(entry+offsets["TypeString"])),"static":bool(u32(entry+offsets["IsStatic"])),"offset":m.q(entry+offsets["Offset"]),"address":hex(m.q(entry+offsets["Address"]))};out["fields"].append(row)
 Path("build/jvm-thread-api.json").write_text(json.dumps(out,indent=2),encoding="utf-8")
 print(json.dumps({"exportCount":len(exports),"fields":out["fields"]},indent=2))
finally:m.close()
