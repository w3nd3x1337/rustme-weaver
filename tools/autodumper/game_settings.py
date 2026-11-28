"""Read the active launcher's persisted RustMe input settings."""
import ctypes
import json
import math
from pathlib import Path


def capture(memory):
    query=memory.k.QueryFullProcessImageNameW
    query.argtypes=[ctypes.c_void_p,ctypes.c_uint32,ctypes.c_wchar_p,ctypes.POINTER(ctypes.c_uint32)]
    buffer=ctypes.create_unicode_buffer(32768);size=ctypes.c_uint32(len(buffer))
    if not query(memory.handle,0,buffer,ctypes.byref(size)):return None
    exe=Path(buffer.value)
    if len(exe.parents)<4:return None
    path=exe.parents[3]/'profiles'/exe.parents[1].name/'settings.json'
    if not path.is_file():return None
    data=json.loads(path.read_text(encoding='utf-8-sig'));general=data['general_settings']
    sensitivity=float(general['mouse_sensitivity']);fov=float(general['fov']);invert=general['mouse_invert']
    if not math.isfinite(sensitivity) or not 0<=sensitivity<=1 or not math.isfinite(fov) or not 30<=fov<=170 or type(invert) is not bool:raise ValueError('Invalid input settings file')
    return dict(path=path.as_posix(),sensitivity=sensitivity,fov=fov,invert=invert,keys=data.get('keybinding_settings',{}))
