"""Carry the scanned JVM layout into the client independently of game codecs."""
def session_metadata(cache):
    pool=cache.get('poolOffset',0x168)
    known={0x128:(0x1c8,0xf8,0xa0),0x168:(0x19a,0x70,0x50)}
    if pool not in known:
        raise ValueError('Unsupported JVM metadata layout; previous session retained')
    name,mirror,super_offset=known[pool]
    return dict(jvmPoolOffset=pool,jvmNameIndexOffset=cache.get('nameIndexOffset') or name,
                jvmMirrorOffset=mirror,jvmSuperOffset=super_offset)
