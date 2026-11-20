import argparse
import json
import pathlib
import re
import struct
from collections import defaultdict
from capstone import Cs, CS_ARCH_X86, CS_MODE_64

parser = argparse.ArgumentParser()
parser.add_argument('analysis', type=pathlib.Path)
parser.add_argument('header', type=pathlib.Path)
parser.add_argument('output', type=pathlib.Path)
args = parser.parse_args()
header = args.header.read_text(encoding='utf-8')
header = header.split('struct JNINativeInterface_ {', 1)[1].split('struct JNIEnv_', 1)[0]
names = re.findall(r'\(JNICALL \*(\w+)\)', header)
data = (args.analysis / 'jvm-rdata.bin').read_bytes()
text = (args.analysis / 'jvm-text.bin').read_bytes()
symbols = {}
for match in re.finditer(rb'[A-Za-z][A-Za-z0-9_]+\x00', data):
    name = match.group()[:-1].decode('ascii')
    if name in names:
        symbols[0xbd0000 + match.start()] = name
evidence = defaultdict(list)
disassembler = Cs(CS_ARCH_X86, CS_MODE_64)
for prefix in (bytes([rex, 0x8d, mod]) for rex in (0x48, 0x4c)
               for mod in (0x05, 0x0d, 0x15, 0x1d, 0x25, 0x2d, 0x35, 0x3d)):
    at = 0
    while True:
        at = text.find(prefix, at)
        if at < 0:
            break
        target = at + 0x10000 + 7 + struct.unpack_from('<i', text, at + 3)[0]
        name = symbols.get(target)
        if name:
            for instruction in disassembler.disasm(text[at:at+96], at + 0x10000):
                if instruction.mnemonic == 'call':
                    match = re.fullmatch(r'qword ptr \[rax(?: \+ (0x[0-9a-f]+))?\]', instruction.op_str)
                    if match:
                        offset = int(match[1] or '0', 16)
                        if offset % 8 == 0 and offset < 240 * 8:
                            evidence[name].append({'slot': offset // 8,
                                'stringRva': hex(target), 'referenceRva': hex(at+0x10000),
                                'callRva': hex(instruction.address)})
                        break
                if instruction.mnemonic in ('ret', 'int3'):
                    break
        at += 3
mapping, ambiguous = {}, {}
for name, references in sorted(evidence.items()):
    slots = {entry['slot'] for entry in references}
    if len(slots) == 1:
        mapping[name] = {'standardSlot': names.index(name) + 4,
                         'runtimeSlot': next(iter(slots)), 'evidence': references}
    else:
        ambiguous[name] = references
result = {'schemaVersion': 1, 'source': 'Checked JNI wrappers in saved JVM image',
          'mapped': mapping, 'ambiguous': ambiguous,
          'missing': [name for name in names if name not in mapping]}
args.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
print(json.dumps({'mapped': len(mapping), 'ambiguous': list(ambiguous),
                  'missing': result['missing']}, indent=2))
