import argparse,base64,json,sys
from pathlib import Path
from cryptography.hazmat.primitives.ciphers import Cipher,algorithms,modes
from cryptography.hazmat.primitives import padding
sys.path.insert(0,str(Path(__file__).resolve().parent))
from current_layout import Layout
parser=argparse.ArgumentParser(description="Decode only exported client skin assets using the resource-loader key")
parser.add_argument("--session",type=Path,required=True)
parser.add_argument("--dump",type=Path,required=True)
args=parser.parse_args();session=json.loads(args.session.read_text(encoding="utf-8-sig"));layout=Layout(session["sourceDump"])
try:
 if layout.data["processId"]!=session["processId"]:raise ValueError("Process mismatch")
 owner="rustme/96942414028029";klass=layout.classes[owner]
 field=next(f for f in layout.fields(owner) if f["name"]=="abstract" and f["access"]&8 and f["type"]=="Ljavax/crypto/spec/SecretKeySpec;")
 mirror=layout.memory.q(layout.memory.q(klass+0x70));key_object=layout.number(mirror+field["offset"])<<3
 if layout.name(key_object)!="javax/crypto/spec/SecretKeySpec":raise ValueError("Resource key type mismatch")
 # Bootstrap offsets independently confirmed by FieldDump for this client.
 key_array=layout.number(key_object+12)<<3
 if key_array<0x10000:raise ValueError("Resource key storage missing")
 size=layout.number(key_array+12)
 if size not in (16,24,32):raise ValueError("Unsupported resource key size")
 key=layout.memory.read(key_array+16,size)
 layout.memory.validate_start(session["processStartUtcTicks"])
finally:layout.memory.close()
manifest=json.loads((args.dump/"catalog.json").read_text(encoding="utf-8"));results=[];counts={}
for row in manifest["resources"]:
 relative=Path(row["file"]);raw=(args.dump/relative).read_bytes()
 try:
  encrypted=base64.b64decode(raw,validate=True);decryptor=Cipher(algorithms.AES(key),modes.ECB()).decryptor();padded=decryptor.update(encrypted)+decryptor.finalize()
  unpadder=padding.PKCS7(128).unpadder();data=unpadder.update(padded)+unpadder.finalize()
  kind=None
  if data.startswith(b"\x89PNG\r\n\x1a\n"):kind="png"
  elif data.startswith(b"glTF"):kind="glb"
  else:
   try:json.loads(data);kind="json"
   except (ValueError,UnicodeDecodeError):pass
  if not kind:raise ValueError("Decoded payload has no expected asset signature")
  target=args.dump/"decoded"/Path(*relative.parts[1:]);target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
  results.append({"source":row["source"],"resource":row["resource"],"file":target.relative_to(args.dump).as_posix(),"format":kind,"bytes":len(data)})
  counts[kind]=counts.get(kind,0)+1
 except (ValueError,TypeError):results.append({"source":row["source"],"resource":row["resource"],"error":"decoding_or_signature_failed"})
key=None
(args.dump/"decoded-catalog.json").write_text(json.dumps({"counts":counts,"resources":results},ensure_ascii=False,indent=2),encoding="utf-8")
print(json.dumps({"decoded":sum(counts.values()),"formats":counts,"failed":sum("error" in r for r in results)}))
