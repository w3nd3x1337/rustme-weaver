"""Read-only capture of validated, surviving projectile and fire-profile objects.
Uses metadata exported by FieldDump for the current process, never old offsets.
"""
import argparse,json,re,struct,math,time,ctypes as c
from pathlib import Path
from datetime import datetime,timezone
from schema_index import Memory
parser=argparse.ArgumentParser();parser.add_argument("--out",type=Path,required=True);parser.add_argument("--scan",action="store_true");args=parser.parse_args()
cache=json.loads(Path(__file__).with_name("fielddump-classes.json").read_text(encoding="utf-8-sig"));classes=dict(zip(cache["names"],(int(v,16) for v in cache["addresses"])));names={v:k for k,v in classes.items()}
schemas={};current=None
for file in [Path("build/ballistics-fields.txt"),Path("build/ballistics-result-fields.txt"),Path("build/fastshoot-request-fields.txt"),Path("build/ballistics-enum-fields.txt")]:
 for line in file.read_text(encoding="utf-8-sig").splitlines():
  head=re.match(r"=== (\S+)  klass (0x[0-9A-Fa-f]+)",line)
  if head:current=head[1];schemas[current]={"klass":int(head[2],16),"fields":[]};continue
  field=re.match(r"\s*(s)?\s+0x([0-9A-Fa-f]+)\s+(\S+)\s+([A-Za-z0-9_$]+)\s*$",line)
  if current and field and not field[1]:schemas[current]["fields"].append({"offset":int(field[2],16),"type":field[3],"name":field[4]})
m=Memory(cache["processId"]);m.validate_start(cache["processStartUtcTicks"])
def text(o):
 if not o or struct.unpack("<I",m.read(o+8,4))[0]<<3!=classes["java/lang/String"]:raise ValueError("Not String")
 coder=m.read(o+16,1)[0];a=struct.unpack("<I",m.read(o+20,4))[0]<<3;n=struct.unpack("<I",m.read(a+12,4))[0]
 if n>512 or coder>1:raise ValueError("Invalid string")
 return m.read(a+16,n).decode("utf-16-le" if coder else "latin1") if n else ""
class Region(c.Structure):
 _fields_=[("base",c.c_uint64),("allocation",c.c_uint64),("allocation_protect",c.c_uint32),("alignment",c.c_uint32),("size",c.c_uint64),("state",c.c_uint32),("protect",c.c_uint32),("kind",c.c_uint32),("padding",c.c_uint32)]
def candidates():
 if not args.scan:
  for path,kind in [("build/ballistics-profile-instances.txt","FireProfilePacketData"),("build/ballistics-trace-instances.txt","BulletTracePacketData")]:
   if not Path(path).exists():continue
   name="ru/rustme/network/gun/"+kind
   for addr in re.findall(r"^\s*(0x[0-9A-Fa-f]+)\s*$",Path(path).read_text(encoding="utf-8-sig"),re.M):yield name,addr
  return
 markers={name:struct.pack("<I",schema["klass"]>>3) for name,schema in schemas.items() if name!="java/lang/Enum"}
 query=m.k.VirtualQueryEx;query.argtypes=[c.c_void_p,c.c_void_p,c.POINTER(Region),c.c_size_t];query.restype=c.c_size_t
 address=0x100000000
 while address<0x800000000:
  region=Region()
  if not query(m.handle,address,c.byref(region),c.sizeof(region)):break
  address=region.base+region.size
  if not region.size or address<=region.base:break
  if region.state!=0x1000 or region.kind!=0x20000 or region.protect&0x100 or region.protect&255 not in (4,8,0x40,0x80):continue
  for offset in range(0,region.size,4*1024*1024):
   base=region.base+offset
   if base>=0x800000000:break
   try:block=m.read(base,min(4*1024*1024,region.size-offset))
   except ValueError:continue
   for name,marker in markers.items():
    pos=-1
    while True:
     pos=block.find(marker,pos+1)
     if pos<0:break
     if pos>=8 and not (base+pos-8)&7:yield name,hex(base+pos-8)
records=[];rejected=0
try:
 for name,addr in candidates():
   kind=name.rsplit("/",1)[1];schema=schemas[name]
   if classes.get(name)!=schema["klass"]:raise ValueError("Schema identity mismatch")
   size=max(f["offset"]+({"J":8,"D":8,"Z":1}.get(f["type"],4)) for f in schema["fields"])
   try:
    o=int(addr,16);raw=m.read(o,size)
    if struct.unpack_from("<I",raw,8)[0]<<3!=schema["klass"]:raise ValueError("Object moved or changed")
    values={}
    for field in schema["fields"]:
     offset,t,n=field["offset"],field["type"],field["name"]
     if t in ("Z","I","J","F","D"):
      value=struct.unpack_from({"Z":"<?","I":"<i","J":"<q","F":"<f","D":"<d"}[t],raw,offset)[0]
      if isinstance(value,float) and not math.isfinite(value):raise ValueError("Nonfinite value")
      values[n]=value
     elif t=="Ljava/lang/String;" and n=="weaponId":values[n]=text(struct.unpack_from("<I",raw,offset)[0]<<3)
     elif n in ("code","state") and "java/lang/Enum" in schemas:
      enum=struct.unpack_from("<I",raw,offset)[0]<<3
      if enum:
       name_field=next(f for f in schemas["java/lang/Enum"]["fields"] if f["name"]=="name")
       values[n]=text(struct.unpack("<I",m.read(enum+name_field["offset"],4))[0]<<3)

    if m.read(o,size)!=raw:raise ValueError("Object changed during read")
    if kind=="FireProfilePacketData" and not(values.get("weaponId") and 0<values.get("bulletSpeed",0)<10000 and 0<=values.get("bulletFriction",-1)<=1):raise ValueError("Invalid profile")
    if kind=="BulletTracePacketData":
     speed=math.sqrt(sum(values[k]**2 for k in ("velocityX","velocityY","velocityZ")))
     if not 0<speed<10000 or not 0<=values.get("friction",-1)<=1:raise ValueError("Invalid trajectory")
     values["velocityMagnitude"]=speed
    records.append({"kind":kind,"address":addr,"values":values})
   except (ValueError,UnicodeError,struct.error) as e:
    rejected+=1
    if rejected<4:print("rejected",kind,addr,str(e))
 m.validate_start(cache["processStartUtcTicks"])
finally:m.close()
args.out.mkdir(parents=True,exist_ok=True)
result={"capturedUtc":datetime.now(timezone.utc).isoformat(),"processId":cache["processId"],"processStartUtcTicks":cache["processStartUtcTicks"],"readOnly":True,"note":"Surviving heap objects; not a packet send log. Units and ownership require separate validation. No proof of server acceptance or fire-rate bypass.","schemas":schemas,"rejected":rejected,"objects":records}
(args.out/"ballistics.json").write_text(json.dumps(result,ensure_ascii=False,indent=2,allow_nan=False),encoding="utf-8")
profiles=[r["values"] for r in records if r["kind"]=="FireProfilePacketData"];unique={json.dumps(r,sort_keys=True):r for r in profiles}
print(json.dumps({"objects":len(records),"rejected":rejected,"profiles":list(unique.values()),"traces":sum(r["kind"]=="BulletTracePacketData" for r in records)},ensure_ascii=False))
