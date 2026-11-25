"""Read-only field schema index for the process selected by FieldDump's cache."""
import argparse
import ctypes as c
import json
import struct
from pathlib import Path


def unsigned5(data, pos):
    value = data[pos] - 1
    pos += 1
    if value < 191:
        return value, pos
    for count in range(1, 5):
        byte = data[pos] - 1
        pos += 1
        value = (value + (byte << (6 * count))) & 0xffffffff
        if byte < 191:
            break
    return value, pos


def parse(data):
    count, pos = unsigned5(data, 0)
    injected, pos = unsigned5(data, pos)
    if count > 8192 or injected > 256:
        raise ValueError("field count")
    rows = []
    for _ in range(count + injected):
        row = []
        for _ in range(5):
            value, pos = unsigned5(data, pos)
            row.append(value)
        if row[2] > 0x100000 or row[3] > 65535 or row[4] > 7:
            raise ValueError("field values")
        for flag in (1, 2, 4):
            if row[4] & flag:
                _, pos = unsigned5(data, pos)
        rows.append(row)
    if len(data) - pos > 8:
        raise ValueError("field stream tail")
    return rows


class Memory:
    def __init__(self, pid):
        self.k = c.WinDLL("kernel32", use_last_error=True)
        self.k.OpenProcess.argtypes = [c.c_uint32, c.c_int, c.c_uint32]
        self.k.OpenProcess.restype = c.c_void_p
        self.k.ReadProcessMemory.argtypes = [c.c_void_p, c.c_void_p, c.c_void_p, c.c_size_t, c.POINTER(c.c_size_t)]
        self.k.GetProcessTimes.argtypes = [c.c_void_p] + [c.POINTER(c.c_uint64)] * 4
        self.k.CloseHandle.argtypes = [c.c_void_p]
        self.handle = self.k.OpenProcess(0x410, False, pid)
        if not self.handle:
            raise c.WinError(c.get_last_error())
        self.symbols = {}
        self.pool_offset=0x168
        self.field_status_offset=0x140
        self.super_offset=0x50
        cache_file=Path(__file__).with_name('fielddump-classes.json')
        if cache_file.exists():
            metadata=json.loads(cache_file.read_text(encoding='utf-8-sig'))
            if metadata.get('processId')==pid:
                self.pool_offset=metadata.get('poolOffset',0x168)
                self.field_status_offset=0x238 if self.pool_offset==0x128 else 0x140
                self.super_offset=0xA0 if self.pool_offset==0x128 else 0x50

    def close(self):
        if self.handle:
            self.k.CloseHandle(self.handle)
            self.handle = None

    def read(self, address, size):
        if address < 65536 or not 0 < size <= 4 * 1024 * 1024:
            raise ValueError("read bounds")
        buf = c.create_string_buffer(size)
        got = c.c_size_t()
        if not self.k.ReadProcessMemory(self.handle, address, buf, size, c.byref(got)) or got.value != size:
            raise ValueError("unreadable memory")
        return buf.raw

    def q(self, address):
        return struct.unpack("<Q", self.read(address, 8))[0]

    def symbol(self, pool, index):
        key = pool, index
        if key not in self.symbols:
            address = self.q(pool + 72 + 8 * index)
            size = struct.unpack("<H", self.read(address + 4, 2))[0]
            if not 0 < size <= 4096:
                raise ValueError("symbol length")
            self.symbols[key] = self.read(address + 6, size).decode("utf-8")
        return self.symbols[key]

    def validate_start(self, ticks):
        creation, exit_time, kernel, user = (c.c_uint64() for _ in range(4))
        if not self.k.GetProcessTimes(self.handle, c.byref(creation), c.byref(exit_time), c.byref(kernel), c.byref(user)):
            raise c.WinError(c.get_last_error())
        if creation.value + 504911232000000000 != int(ticks):
            raise ValueError("FieldDump cache belongs to another process instance")


def schema(memory, klass, window=4096, expected_fields=None):
    pool = memory.q(klass + memory.pool_offset)
    anchor = memory.q(klass + memory.field_status_offset)
    expected_count = struct.unpack('<I', memory.read(anchor, 4))[0]
    if not 0 < expected_count <= 8448:
        return None
    if anchor < 0x10000 + window:
        return None
    start = anchor - window
    try:
        block = memory.read(start, window * 2)
    except ValueError:
        try:
            block = memory.read(start, window)
        except ValueError:
            return schema(memory, klass, window // 2, expected_fields) if window > 32 else None
    # The field-status array follows the field stream in this JVM. Prefer the
    # nearest preceding allocation that resolves in the owner's constant pool.
    positions = list(range(window - 8, -1, -8)) + list(range(window, len(block) - 8, 8))
    for pos in positions:
        size = struct.unpack_from("<i", block, pos)[0]
        if not 4 <= size <= 262144 or pos + 4 + size > len(block):
            continue
        try:
            rows = parse(block[pos + 4:pos + 4 + size])
            if len(rows) != expected_count:
                continue
            result = []
            for name, sig, offset, access, flags in rows:
                n, s = memory.symbol(pool, name), memory.symbol(pool, sig)
                element = s.lstrip("[")
                if not element or not ((len(element) == 1 and element in "BCDFIJSZ") or (element.startswith("L") and len(element) > 2 and element.endswith(";"))):
                    raise ValueError("invalid field descriptor")
                if not n or any(ord(char) < 32 or char in ".;[/()<>" for char in n) or (not access & 8 and offset < 12):
                    raise ValueError("invalid field name/offset")
                result.append({"name": n, "type": s, "offset": offset, "access": access, "flags": flags})
            if expected_fields is not None and sorted([[f['name'], f['type'], f['access'] & 8] for f in result]) != expected_fields:
                continue
            return {"fields": result, "stream": hex(start + pos), "statusBack": anchor - start - pos,
                    "fieldBytes": __import__("base64").b64encode(block[pos:pos + 4 + size]).decode()}
        except (ValueError, IndexError, UnicodeError, struct.error):
            continue
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", type=Path, default=Path(__file__).with_name("fielddump-classes.json"))
    parser.add_argument("--output", type=Path, default=Path(__file__).with_name("schema-index.json"))
    args = parser.parse_args()
    cache = json.loads(args.cache.read_text(encoding="utf-8-sig"))
    memory = Memory(cache["processId"])
    try:
        memory.validate_start(cache["processStartUtcTicks"])
        classes = []
        for name, address in zip(cache["names"], cache["addresses"]):
            if not name.startswith(("rustme/", "ru/rustme/", "ru/meproject/")) or "$$Lambda" in name:
                continue
            try:
                klass = int(address, 16)
                entry = schema(memory, klass)
                if not entry:
                    try:
                        count = struct.unpack("<I", memory.read(memory.q(klass + memory.field_status_offset), 4))[0]
                        if 0 < count <= 1024:
                            entry = schema(memory, klass, 65536)
                    except ValueError:
                        pass
                if entry:
                    entry.update(name=name, klass=address, superKlass=hex(memory.q(klass + memory.super_offset)))
                    classes.append(entry)
            except ValueError:
                continue
        memory.validate_start(cache["processStartUtcTicks"])
        args.output.write_text(json.dumps({"processId": cache["processId"], "processStartUtcTicks": cache["processStartUtcTicks"],
                                          "classes": classes}, ensure_ascii=False, indent=2), encoding="utf-8")
        print("Indexed", len(classes), "classes ->", args.output)
    finally:
        memory.close()


if __name__ == "__main__":
    main()
