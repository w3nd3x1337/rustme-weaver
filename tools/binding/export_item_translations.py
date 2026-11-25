# Read-only extraction of client localization strings from live Java maps.
exec(open('tools/binding/export_current_icons.py',encoding='utf-8-sig').read().split('rows = {}')[0])
markers=[struct.pack('<I',l.classes[n]>>3) for n in ('java/util/HashMap$Node','java/util/LinkedHashMap$Entry','java/util/concurrent/ConcurrentHashMap$Node') if n in l.classes]
translations={}
try:
 for base,size in regions():
  for offset in range(0,size,4*1024*1024):
   try:block=l.memory.read(base+offset,min(4*1024*1024,size-offset))
   except ValueError:continue
   for marker in markers:
    pos=-1
    while True:
     pos=block.find(marker,pos+1)
     if pos<0:break
     node=base+offset+pos-8
     if pos<8 or node&7:continue
     try:
      key=l.ref(node,'key');value=l.ref(node,'val' if l.name(node)=='java/util/concurrent/ConcurrentHashMap$Node' else 'value')
      if l.name(key)!='java/lang/String' or l.name(value)!='java/lang/String':continue
      k=text(key);v=text(value)
      if 0<len(k)<180 and 0<len(v)<240 and any('\u0400'<=ch<='\u04ff' for ch in v):translations[k]=v
     except (ValueError,UnicodeError):pass
 l.memory.validate_start(session['processStartUtcTicks'])
finally:l.memory.close()
out=ROOT/'tools/binding/captures/live-item-translations.json';out.write_text(json.dumps(translations,ensure_ascii=False,indent=2),encoding='utf-8');print('Russian entries:',len(translations));print(json.dumps({k:v for k,v in translations.items() if any(t in k for t in ('assault','rock','lr300','potato','bolt_rifle'))},ensure_ascii=False))

item_names={k[len("rustme.item."):-len(".displayname")]:v for k,v in translations.items() if k.startswith("rustme.item.") and k.endswith(".displayname")}
if not item_names:raise ValueError("No client item localization found")
asset=ROOT/"assets/lang/items_ru.tsv"
asset.parent.mkdir(parents=True,exist_ok=True)
asset.write_text("".join(k+"\t"+v+"\n" for k,v in sorted(item_names.items()) if "\t" not in v and "\n" not in v and "\r" not in v),encoding="utf-8")
print(f"Exported {len(item_names)} item names to {asset}")
