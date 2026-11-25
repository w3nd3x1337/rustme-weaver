import argparse
import base64
import csv
import hashlib
import json
import struct
from datetime import datetime, timezone
from pathlib import Path

from schema_index import Memory, schema


def main():
    parser = argparse.ArgumentParser(description='Read field offsets from a running JVM selected by the FieldDump cache.')
    parser.add_argument('--cache', type=Path, default=Path(__file__).with_name('fielddump-classes.json'))
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    cache = json.loads(args.cache.read_text(encoding='utf-8-sig'))
    if len(cache['names']) != len(cache['addresses']) or not cache['names']:
        raise ValueError('Invalid or empty class cache')
    captured = datetime.now(timezone.utc).isoformat()
    shapes_path = Path(__file__).with_name('field-shapes-20261122.json')
    shapes = json.loads(shapes_path.read_text(encoding='utf-8')) if shapes_path.exists() else {}
    classes, unresolved = [], []
    memory = Memory(cache['processId'])
    try:
        memory.validate_start(cache['processStartUtcTicks'])
        for name, address in zip(cache['names'], cache['addresses']):
            klass = int(address, 16)
            try:
                anchor = memory.q(klass + memory.field_status_offset)
                count = struct.unpack('<I', memory.read(anchor, 4))[0]
                if count == 0:
                    entry = {'fields': [], 'declaredFieldCount': 0}
                else:
                    expected_fields = shapes.get(name)
                    entry = schema(memory, klass, expected_fields=expected_fields)
                    if entry is None and count <= 8448:
                        entry = schema(memory, klass, 65536, expected_fields=expected_fields)
                    if entry is None:
                        raise ValueError(f'Field stream not decoded; declared count {count}')
                    entry['declaredFieldCount'] = count
                    expected = base64.b64decode(entry['fieldBytes'])
                    raw = memory.read(int(entry['stream'], 16), len(expected))
                    if raw != expected:
                        raise ValueError('Field stream changed during capture')
                entry.update(name=name, klass=address, superKlass=hex(memory.q(klass + memory.super_offset)))
                classes.append(entry)
            except (ValueError, OSError, struct.error) as error:
                unresolved.append({'name': name, 'klass': address, 'reason': str(error)})
        memory.validate_start(cache['processStartUtcTicks'])
    finally:
        memory.close()
    if not classes or not any(c['fields'] for c in classes):
        raise RuntimeError('No field offsets captured')
    args.out.mkdir(parents=True, exist_ok=False)
    result = {
        'capturedUtc': captured,
        'processId': cache['processId'],
        'processStartUtcTicks': cache['processStartUtcTicks'],
        'source': 'ReadProcessMemory: live JVM metadata',
        'loadedClasses': len(cache['names']),
        'decodedClasses': len(classes),
        'fieldCount': sum(len(c['fields']) for c in classes),
        'unresolvedClassCount': len(unresolved),
        'classes': classes,
        'unresolvedClasses': unresolved,
    }
    (args.out / 'offsets.json').write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding='utf-8')
    with (args.out / 'offsets.tsv').open('w', encoding='utf-8-sig', newline='') as output:
        writer = csv.writer(output, delimiter='\t')
        writer.writerow(['class', 'field', 'type', 'offset_decimal', 'offset_hex', 'static', 'access', 'klass'])
        for cl in classes:
            for field in cl['fields']:
                writer.writerow([cl['name'], field['name'], field['type'], field['offset'], hex(field['offset']), bool(field['access'] & 8), field['access'], cl['klass']])
    summary = {key: value for key, value in result.items() if key not in ('classes', 'unresolvedClasses')}
    summary['files'] = {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in args.out.iterdir() if p.is_file()}
    (args.out / 'summary.json').write_text(json.dumps(summary, ensure_ascii=False, indent=2), encoding='utf-8')
    print(json.dumps(summary, ensure_ascii=False))


if __name__ == '__main__':
    main()
