import argparse, hashlib, json, zipfile
from pathlib import Path, PurePosixPath
from datetime import datetime, timezone

parser=argparse.ArgumentParser(description="Export skin resources without altering the client")
parser.add_argument("--client",type=Path,required=True)
parser.add_argument("--out",type=Path,required=True)
args=parser.parse_args()
args.out.mkdir(parents=True,exist_ok=False)
rows=[];weapons={};archives=[]
for label,path in [("client",args.client/"minecraft.jar"),("resourcepack",args.client/"resourcepacks/rustme-rp.zip")]:
 with zipfile.ZipFile(path) as archive:
  archives.append({"source":label,"path":str(path),"size":path.stat().st_size})
  for info in archive.infolist():
   name=info.filename;parts=PurePosixPath(name)
   if info.is_dir() or parts.is_absolute() or ".." in parts.parts:continue
   if not ("/skins/" in name or name.startswith("assets/minecraft/models/weapons/")):continue
   data=archive.read(info);kind="encoded_or_unknown"
   if data.startswith(b"\x89PNG\r\n\x1a\n"):kind="png"
   elif data.startswith(b"glTF"):kind="glb"
   else:
    try:json.loads(data);kind="json"
    except (ValueError,UnicodeDecodeError):pass
   target=args.out/"raw"/label/Path(*parts.parts);target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
   rows.append({"source":label,"resource":name,"file":target.relative_to(args.out).as_posix(),"bytes":len(data),"sha256":hashlib.sha256(data).hexdigest(),"format":kind})
   prefix="assets/minecraft/models/weapons/"
   if label=="client" and name.startswith(prefix):
    tail=name[len(prefix):].split("/")
    if len(tail)==2 and tail[0]!="ammo" and tail[1].endswith(".glb"):
     weapon=tail[0];skin=Path(tail[1]).stem;icon=f"assets/minecraft/textures/gui/icons/skins/{weapon}_{skin}.png"
     weapons.setdefault(weapon,[]).append({"variant":skin,"model":name,"icon":icon if icon in archive.namelist() else None,"mapping":"resource_filename"})
counts={kind:sum(r["format"]==kind for r in rows) for kind in sorted({r["format"] for r in rows})}
manifest={"capturedUtc":datetime.now(timezone.utc).isoformat(),"archives":archives,"resourceCount":len(rows),"formats":counts,"weapons":weapons,"resources":rows}
(args.out/"catalog.json").write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding="utf-8")
lines=["weapon\tvariant\tmodel\ticon"]
for weapon,variants in sorted(weapons.items()):
 for row in variants:lines.append("\t".join([weapon,row["variant"],row["model"],row["icon"] or ""]))
(args.out/"weapons.tsv").write_text("\n".join(lines)+"\n",encoding="utf-8")
print(json.dumps({"folder":str(args.out.resolve()),"resources":len(rows),"formats":counts,"weaponTypes":len(weapons),"weaponVariants":sum(map(len,weapons.values()))},ensure_ascii=False))
