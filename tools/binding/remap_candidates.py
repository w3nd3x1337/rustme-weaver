import hashlib
import json
import re
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent
CAPTURE = ROOT / 'captures/remap-20261122'
old = json.loads((ROOT / 'hit-current-schemas.json').read_text(encoding='utf-8-sig'))
new = json.loads((CAPTURE / 'new-schema-index.json').read_text(encoding='utf-8-sig'))
template = json.loads((CAPTURE / 'binding-template.json').read_text(encoding='utf-8-sig'))
indexes = [{c['name']: c for c in data['classes']} for data in (old, new)]
colors = [{name: '?' for name in index} for index in indexes]
history = []
for depth in range(4):
    refined = []
    for index, previous in zip(indexes, colors):
        def descriptor(value):
            return re.sub(r'L(rustme/[^;]+);', lambda m: 'L' + (previous.get(m[1], '?') if depth else '?') + ';', value)
        result = {}
        for name, cl in index.items():
            fields = sorted((descriptor(f['type']), f['access'] & 0x58) for f in cl['fields'])
            result[name] = hashlib.sha256(repr(fields).encode()).hexdigest()
        refined.append(result)
    colors = refined
    reverse = defaultdict(list)
    for name, color in colors[1].items():
        reverse[color].append(name)
    history.append({name: reverse[color] for name, color in colors[0].items()})
report = []
for entry in template['classes']:
    name = entry['name']
    candidates = [name] if name in indexes[1] else []
    level = -1
    if not candidates:
        for depth, matches in enumerate(history):
            if matches.get(name):
                candidates, level = matches[name], depth
    report.append(dict(key=entry['key'], old=name, depth=level, candidates=candidates))
(CAPTURE / 'candidates.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
for row in report:
    print(row['key'], row['depth'], len(row['candidates']), ', '.join(row['candidates'][:6]))
