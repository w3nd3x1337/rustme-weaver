"""Build a single-file Windows package using the installed Python stdlib and csc."""
from pathlib import Path
import hashlib, io, json, os, subprocess, sys, zipfile

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'dist'
OUT.mkdir(exist_ok=True)
payload = ROOT / 'build/package.zip'
payload.parent.mkdir(exist_ok=True)
runtime = ROOT / 'bin/FreeCum/Release'
required = [runtime/'weaver.dll', runtime/'Loader.exe', ROOT/'Loader/weaver.Loader.exe',
            ROOT/'build/package-tools/FieldDump.exe', ROOT/'tools/binding/RustmeEsp.exe']
for file in required:
    if not file.is_file(): raise SystemExit('Missing build output: ' + str(file))
python_root = Path(sys.executable).parent
manifest = []
with zipfile.ZipFile(payload, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
    def add(file, name=None):
        name = name or file.relative_to(ROOT).as_posix()
        z.write(file, name)
        manifest.append({'path':name, 'sha256':hashlib.sha256(file.read_bytes()).hexdigest()})
    for file in required: add(file, 'tools/binding/FieldDump.exe' if file.name == 'FieldDump.exe' else None)
    add(ROOT/'start.ps1')
    # Binding inspects these source declarations; this is a runtime dependency.
    add(ROOT/'src/client/game/game.cpp')
    for folder in ('assets', 'Loader/assets'):
        for file in sorted((ROOT/folder).rglob('*')):
            if file.is_file() and 'previews' not in file.parts: add(file)
    for file in sorted((ROOT/'tools/binding').glob('*.py')): add(file)
    for file in sorted((ROOT/'tools/binding').glob('field-shapes*.json')): add(file)
    for file in sorted((ROOT/'tools/binding').glob('*.txt')):
        if 'log' not in file.name and file.name != 'icons.txt': add(file)
    for file in python_root.glob('*.dll'): add(file, 'runtime/python/' + file.name)
    add(python_root/'python.exe', 'runtime/python/python.exe')
    add(python_root/'LICENSE.txt', 'runtime/python/LICENSE.txt')
    for file in (python_root/'DLLs').glob('*'):
        if file.is_file(): add(file, 'runtime/python/DLLs/' + file.name)
    stdlib = io.BytesIO()
    with zipfile.ZipFile(stdlib, 'w', zipfile.ZIP_DEFLATED) as lib:
        for file in sorted((python_root/'Lib').rglob('*.py')):
            rel = file.relative_to(python_root/'Lib')
            if any(p in ('site-packages','test','tests','__pycache__','idlelib','tkinter','ensurepip') for p in rel.parts): continue
            lib.write(file, rel.as_posix())
    z.writestr('runtime/python/python312.zip', stdlib.getvalue())
    z.writestr('runtime/python/python312._pth', 'python312.zip\nDLLs\n.\n../../tools/binding\n')
    z.writestr('package-manifest.json', json.dumps(manifest, indent=2))
package_id = hashlib.sha256(payload.read_bytes()).hexdigest()[:16]
stub = (ROOT/'tools/package/Bootstrap.cs').read_text().replace('@PACKAGE_ID@', package_id)
source = ROOT/'build/Bootstrap.cs'
source.write_text(stub, encoding='utf-8-sig')
csc = Path(os.environ['WINDIR'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
args = [str(csc), '/nologo','/target:winexe','/platform:x64','/optimize+',
        '/reference:System.IO.Compression.dll','/reference:System.IO.Compression.FileSystem.dll',
        '/reference:System.Windows.Forms.dll','/out:'+str(OUT/'weaver.exe'),
        '/resource:'+str(payload)+',payload.zip','/win32manifest:'+str(ROOT/'Loader/app.manifest'),str(source)]
subprocess.run(args, check=True)
print('Built: ' + str(OUT/'weaver.exe'))
