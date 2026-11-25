import importlib.util,json
from pathlib import Path
p=Path('tools/binding/latest-offset-capture.txt').read_text().strip(); d=Path(p)
spec=importlib.util.spec_from_file_location('schema',Path('tools/binding/schema_index.py'))
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
cache=json.loads((d/'fielddump-classes.json').read_text(encoding='utf-8-sig'))
mem=m.Memory(cache['processId']); classes=[]; missing=[]
try:
 mem.validate_start(cache['processStartUtcTicks'])
 for name,addr in zip(cache['names'],cache['addresses']):
  try:
   k=int(addr,16); entry=m.schema(mem,k)
   if not entry:
    count=int.from_bytes(mem.read(mem.q(k+0x140),4),'little')
    if 0<count<=1024: entry=m.schema(mem,k,65536)
   if entry:
    entry.update(name=name,klass=addr,superKlass=hex(mem.q(k+0x50)));classes.append(entry)
   else: missing.append(name)
  except (ValueError,OSError): missing.append(name)
 mem.validate_start(cache['processStartUtcTicks'])
finally: mem.close()
result={'processId':cache['processId'],'processStartUtcTicks':cache['processStartUtcTicks'],'loadedClasses':len(cache['names']),'classes':classes,'unresolvedClasses':missing}
(d/'all-schema-index.json').write_text(json.dumps(result,ensure_ascii=False,indent=2),encoding='utf-8')
with (d/'all-offsets.tsv').open('w',encoding='utf-8') as f:
 f.write('class\tfield\ttype\toffset_decimal\toffset_hex\tstatic\n')
 for cl in classes:
  for x in cl['fields']: f.write(f"{cl['name']}\t{x['name']}\t{x['type']}\t{x['offset']}\t{hex(x['offset'])}\t{bool(x['access']&8)}\n")
print('Loaded:',len(cache['names']),'schemas:',len(classes),'fields:',sum(len(x['fields']) for x in classes),'unresolved:',len(missing))
