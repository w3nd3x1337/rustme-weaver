"""Find class owners by interned constant-pool type references."""
import struct


def owners(graph,target,static_only=True,symbol_source=None):
    source=target if target in graph.classes else symbol_source
    if source not in graph.classes:return []
    pool=graph.memory.q(graph.classes[source]+graph.memory.pool_offset)
    count=graph.number(pool+60);patterns=set()
    for index in range(1,min(count,65536)):
        try:
            text=graph.memory.symbol(pool,index)
            if text in (target,'L'+target+';'):patterns.add(graph.memory.q(pool+72+index*8).to_bytes(8,'little'))
        except (ValueError,OSError,UnicodeError):pass
    result=[]
    for name,entry in graph.schemas.items():
        if not name.startswith(('rustme/','ru/rustme/')) or '$$Lambda' in name:continue
        if static_only and not any(f['access']&8 and f['type'].startswith('L') for f in entry['fields']):continue
        try:
            cp=graph.memory.q(graph.classes[name]+graph.memory.pool_offset);length=graph.number(cp+60)
            if not 1<length<65536:continue
            slots=graph.memory.read(cp+72,length*8)
            if any((position:=slots.find(pattern))>=0 and position%8==0 for pattern in patterns):result.append(entry)
        except (ValueError,OSError,struct.error):pass
    return result
