"""Rebind a proven loot-widget layout against the current JVM field schema."""

def rebind(reference, cache, snapshot):
    classes=dict(zip(cache['names'],cache['addresses']))
    schemas={row['name']:row for row in snapshot['classes']}
    names={int(row['klass'],16):row['name'] for row in snapshot['classes']}
    def fields(name):
        seen=set()
        while name and name not in seen:
            seen.add(name);row=schemas.get(name)
            if not row:break
            yield from row['fields']
            name=names.get(int(row['superKlass'],16))
    layout=dict(reference['layout'])
    layout.update(processId=cache['processId'],processStartUtcTicks=cache['processStartUtcTicks'])
    for role,name in reference['roles'].items():
        if name not in classes:return None
        layout[role]=classes[name]
    for key,check in reference['checks'].items():
        matching=[f for f in fields(reference['roles'][check['role']]) if f['name']==check['name'] and f['type']==check['type'] and not f['access']&8]
        if len(matching)!=1:return None
        layout[key]=matching[0]['offset']
    return layout
