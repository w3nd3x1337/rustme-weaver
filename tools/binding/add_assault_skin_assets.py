"""Generate AR surface-color variants for the native, standard-geometry renderer."""
from pathlib import Path
import json,struct,re,io
from PIL import Image
root=Path("assets/skins/embedded/assault_rifle");out=Path("assets/skins/native/assault_rifle");out.mkdir(parents=True,exist_ok=True)
rcpath=Path("src/client/modules/visuals/skin_bundle.rc");rc=rcpath.read_text();marker="// AR native texture variants\n"
if marker in rc:rc=rc.split(marker)[0]
next_id=max(map(int,re.findall(r"^(\d+) RCDATA",rc,re.M)))+1;rc+=marker;ids={}
def resource(name,data):
 global rc,next_id
 if name in ids:return ids[name]
 path=out/name;path.write_bytes(data);ids[name]=next_id;rc+=f'{next_id} RCDATA "{path.as_posix()}"\n';next_id+=1;return ids[name]
def images(path):
 b=path.read_bytes();n=struct.unpack_from("<I",b,12)[0];d=json.loads(b[20:20+n]);off=20+n;length,kind=struct.unpack_from("<II",b,off);binary=b[off+8:off+8+length];data=[]
 for texture in d["textures"]:
  image=d["images"][texture["source"]];view=d["bufferViews"][image["bufferView"]];data.append(binary[view.get("byteOffset",0):view.get("byteOffset",0)+view["byteLength"]])
 return data
base=images(root/"default.glb");source0=resource("default-0.png",base[0]);source1=resource("default-1.png",base[1]);image=Image.open(io.BytesIO(base[1]));empty=Image.new("RGBA",image.size,(0,0,0,0));buf=io.BytesIO();empty.save(buf,format="PNG");clear=resource("clear-overlay.png",buf.getvalue());variants=[];report=[]
paths=sorted(root.glob("*.glb"),key=lambda p:({"black_gold":0,"heat_seeker":1,"rainbow_pony":2}.get(p.stem,3),p.stem))
for path in paths:
 if path.stem=="default":continue
 target=images(path)[0];size0=Image.open(io.BytesIO(base[0])).size;image=Image.open(io.BytesIO(target)).convert("RGBA");original_size=image.size
 if image.size!=size0:image=image.resize(size0,Image.Resampling.LANCZOS);buffer=io.BytesIO();image.save(buffer,format="PNG");target=buffer.getvalue()
 dst=resource(path.stem+"-0.png",target);variants.append((path.stem,dst));report.append({"variant":path.stem,"sourceSize":original_size,"runtimeSize":size0,"geometry":"standard weapon; cosmetic mesh additions not applied"})
rcpath.write_text(rc)
p=Path("src/client/modules/visuals/native_skin_catalog.hpp");s=p.read_text();s="\n".join(line for line in s.split("\n") if not line.startswith(' {"assault_rifle",'))
a=s.index("inline const std::vector<Variant> variants{");b=s.index("\n",a)+1
entries="".join(' {"assault_rifle","'+name+'",{{0,'+str(source0)+','+str(dst)+'},{1,'+str(source1)+','+str(clear)+'}}},\n' for name,dst in variants)
s=s[:b]+entries+s[b:];a=s.index("inline const std::vector<Weapon> catalog{");b=s.index("\n",a)+1;s=s[:b]+' {"assault_rifle",{"default",'+",".join('"'+name+'"' for name,_ in variants)+'}},\n'+s[b:];p.write_text(s)
Path("build/assault-rifle-native-skins.json").write_text(json.dumps(report,indent=2));print("Added AR color variants",len(variants));print("Base texture sizes",[Image.open(io.BytesIO(b)).size for b in base])
