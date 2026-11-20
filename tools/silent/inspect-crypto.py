import ctypes as c
import hashlib
import json
import os
import pathlib
import struct
import sys
import time
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes

pid = int(sys.argv[1])
session = json.loads(pathlib.Path(sys.argv[2]).read_text(encoding='utf-8-sig'))
root = pathlib.Path(sys.argv[3])
if session['processId'] != pid:
    raise RuntimeError('Session PID mismatch')

kernel = c.WinDLL('kernel32', use_last_error=True)
class MemoryInfo(c.Structure):
    _fields_ = [('base', c.c_void_p), ('allocation', c.c_void_p), ('allocation_protect', c.c_uint32), ('partition', c.c_uint16), ('size', c.c_size_t), ('state', c.c_uint32), ('protect', c.c_uint32), ('kind', c.c_uint32)]
kernel.OpenProcess.argtypes = [c.c_uint32, c.c_int, c.c_uint32]
kernel.OpenProcess.restype = c.c_void_p
kernel.ReadProcessMemory.argtypes = [c.c_void_p, c.c_void_p, c.c_void_p, c.c_size_t, c.POINTER(c.c_size_t)]
kernel.ReadProcessMemory.restype = c.c_int
kernel.VirtualQueryEx.argtypes = [c.c_void_p, c.c_void_p, c.POINTER(MemoryInfo), c.c_size_t]
kernel.VirtualQueryEx.restype = c.c_size_t
kernel.CloseHandle.argtypes = [c.c_void_p]
handle = kernel.OpenProcess(0x410, False, pid)
if not handle:
    raise OSError(c.get_last_error(), 'OpenProcess read-only')

def read(address, size):
    if not address or address < 0x10000 or size < 0 or size > 16*1024*1024:
        raise ValueError('Invalid read range')
    buffer = c.create_string_buffer(size)
    copied = c.c_size_t()
    if not kernel.ReadProcessMemory(handle, address, buffer, size, c.byref(copied)) or copied.value != size:
        raise OSError(c.get_last_error(), 'ReadProcessMemory')
    return buffer.raw

def u32(address): return struct.unpack('<I', read(address, 4))[0]
def u64(address): return struct.unpack('<Q', read(address, 8))[0]
def oop(address): return u32(address) << session['oopShift']

def regions():
    address = 0
    while address < 0x7fffffffffff:
        info = MemoryInfo()
        if not kernel.VirtualQueryEx(handle, address, c.byref(info), c.sizeof(info)):
            break
        next_address = (info.base or 0) + info.size
        if next_address <= address:
            break
        if info.state == 0x1000 and info.kind == 0x20000 and not info.protect & 0x100 and info.protect & 255 not in (0, 1, 0x10):
            yield info.base, info.size
        address = next_address

def class_name(klass):
    pool = u64(klass + 0x168)
    if u64(pool + 24) != klass:
        raise ValueError('Pool owner mismatch')
    length = u32(pool + 60)
    this_index = struct.unpack('<H', read(klass + 0x19a, 2))[0]
    if not 0 < this_index < length <= 65535:
        raise ValueError('Invalid class index')
    index = (u64(pool + 72 + this_index*8) >> 16) & 65535
    if not 0 < index < length:
        raise ValueError('Invalid name index')
    symbol = u64(pool + 72 + index*8)
    size = struct.unpack('<H', read(symbol + 4, 2))[0]
    if not 0 < size <= 256:
        raise ValueError('Invalid symbol')
    return read(symbol + 6, size).decode('utf-8')

capture = (root/'outgoing-packets.bin').read_bytes()
records, position = [], 12
while position + 52 <= len(capture):
    tick, socket, api, length, size = struct.unpack_from('<QQIII', capture, position)
    if size > 2048 or position + 52 + size > len(capture):
        break
    angles = struct.unpack_from('<6f', capture, position + 28)
    records.append((position, socket, api, length, size, angles, capture[position+52:position+52+size]))
    position += 52 + size
counts = {}
for _, socket, api, length, _, _, _ in records:
    if api == 2 and length > 20:
        counts[socket] = counts.get(socket, 0) + 1
target_socket = max(counts, key=counts.get)
target_records = [r for r in records if r[1] == target_socket and r[2] == 2]
ciphertext = b''.join(r[6] for r in target_records)

def test_key(key):
    decrypted = Cipher(algorithms.AES(key), modes.CFB8(bytes(16))).decryptor().update(ciphertext)
    at, matching, values, best = 0, 0, set(), []
    for record in target_records:
        size, angles = record[4], record[5]
        plain = decrypted[at:at+size]
        at += size
        matched = False
        for index, angle in enumerate(angles):
            if not .01 < abs(angle) < 100000:
                continue
            for fmt in ('<f', '>f'):
                needle = struct.pack(fmt, angle)
                offset = plain.find(needle)
                if offset >= 0:
                    matched = True
                    values.add(round(angle, 2))
                    if len(best) < 20:
                        best.append({'field':index,'offset':offset,'encoding':fmt})
        matching += int(matched)
    return matching, len(values), best, decrypted

try:
    memory_regions = list(regions())
    minecraft = int(session['minecraftKlass'], 0)
    vptr = read(minecraft, 8)
    lower, upper = minecraft & ~0x3fffffff, (minecraft & ~0x3fffffff) + 0x40000000
    crypto_klass = None
    started = time.monotonic()
    for base, size in memory_regions:
        begin, end = max(base, lower), min(base+size, upper)
        for address in range(begin, end, 4*1024*1024):
            data = read(address, min(4*1024*1024, end-address))
            at = 0
            while True:
                at = data.find(vptr, at)
                if at < 0:
                    break
                candidate = address + at
                at += 8
                if candidate & 7:
                    continue
                try:
                    if class_name(candidate) == 'com/sun/crypto/provider/AESCrypt':
                        crypto_klass = candidate
                        break
                except (OSError, ValueError, UnicodeError):
                    pass
            if crypto_klass:
                break
        if crypto_klass:
            break
    if not crypto_klass:
        raise RuntimeError('AESCrypt metadata not found')
    raw_klass = (crypto_klass - int(session['klassBase'], 0)) >> session['klassShift']
    needle = struct.pack('<I', raw_klass)
    tried, found, scanned, objects = set(), None, 0, 0
    for base, size in memory_regions:
        if base >= lower or base + size > lower:
            continue
        for address in range(base, base+size, 4*1024*1024):
            if time.monotonic() - started > 120:
                raise RuntimeError('Read-only scan time limit reached')
            chunk = min(4*1024*1024, base+size-address)
            try:
                data = read(address, chunk)
            except OSError:
                continue
            scanned += len(data)
            at = 0
            while True:
                at = data.find(needle, at)
                if at < 0:
                    break
                candidate = address + at - 8
                at += 4
                if candidate & 7:
                    continue
                try:
                    key_array, schedule = oop(candidate + 28), oop(candidate + 24)
                    length = u32(key_array + 12)
                    if length not in (16,24,32) or u32(schedule + 12) not in (44,52,60):
                        continue
                    key = read(key_array + 16, length)
                    if oop(candidate+28) != key_array or key in tried:
                        continue
                    tried.add(key)
                    objects += 1
                    matching, distinct, matches, plain = test_key(key)
                    if matching >= 5 and distinct >= 3:
                        found = {'pid':pid,'socket':str(target_socket),'key':key.hex(),'keyFingerprint':hashlib.sha256(key).hexdigest()[:16],'matchingRecords':matching,'distinctAngles':distinct,'matches':matches,'encoding':'AES/CFB8','sourceClass':'com/sun/crypto/provider/AESCrypt'}
                        output = bytearray(capture)
                        cursor = 0
                        for record in target_records:
                            position, _, _, _, size, _, _ = record
                            output[position+52:position+52+size] = plain[cursor:cursor+size]
                            cursor += size
                        (root/'decrypted-packets.bin').write_bytes(output)
                        (root/'matched-game-cipher.json').write_text(json.dumps(found,indent=2))
                        break
                except (OSError,ValueError,struct.error):
                    pass
            if found:
                break
        (root/'crypto-status.json').write_text(json.dumps({'running':not bool(found),'scannedBytes':scanned,'candidateKeys':objects,'matched':bool(found)}))
        if found:
            break
    report={'pid':pid,'matched':bool(found),'scannedBytes':scanned,'candidateKeys':objects,'elapsedSeconds':round(time.monotonic()-started,2)}
    if found:
        report.update({k:found[k] for k in ('keyFingerprint','matchingRecords','distinctAngles','encoding')})
    (root/'crypto-report.json').write_text(json.dumps(report,indent=2))
    print(json.dumps(report))
finally:
    kernel.CloseHandle(handle)
