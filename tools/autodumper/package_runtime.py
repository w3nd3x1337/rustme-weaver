from pathlib import Path
import shutil
import sys
import zipfile

root = Path(__file__).resolve().parent / 'runtime'
root.mkdir(exist_ok=True)
base = Path(sys.base_prefix)
for name in ('python.exe', 'python3.dll', f'python{sys.version_info.major}{sys.version_info.minor}.dll', 'vcruntime140.dll', 'vcruntime140_1.dll'):
    source = base / name
    if source.exists():
        shutil.copy2(source, root / name)
dlls = root / 'DLLs'
dlls.mkdir(exist_ok=True)
for source in (base / 'DLLs').iterdir():
    if source.suffix.lower() in ('.pyd', '.dll'):
        shutil.copy2(source, dlls / source.name)
archive_name = f'python{sys.version_info.major}{sys.version_info.minor}.zip'
with zipfile.ZipFile(root / archive_name, 'w', zipfile.ZIP_DEFLATED) as archive:
    for source in (base / 'Lib').rglob('*.py'):
        relative = source.relative_to(base / 'Lib')
        if any(part in ('site-packages', '__pycache__', 'test', 'tests', 'idlelib', 'tkinter', 'ensurepip', 'venv') for part in relative.parts):
            continue
        archive.write(source, relative.as_posix())
(root / f'python{sys.version_info.major}{sys.version_info.minor}._pth').write_text(archive_name + '\nDLLs\n..\n..\\..\\binding\n', encoding='ascii')
license_file = base / 'LICENSE.txt'
if license_file.exists():
    shutil.copy2(license_file, root / 'LICENSE.txt')
print('Локальная среда Python упакована: ' + str(root))
