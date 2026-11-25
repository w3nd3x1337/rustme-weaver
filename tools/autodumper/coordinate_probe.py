import ctypes as c
import math
import struct
import time


def bind_axes(fields, values, reference, tolerance=.02):
    import itertools
    matches=[]
    for order in itertools.permutations(range(6)):
        lo=[values[i] for i in order[:3]]
        hi=[values[i] for i in order[3:]]
        extents=[high-low for low,high in zip(lo,hi)]
        if not (.2<extents[0]<1.5 and .2<extents[2]<1.5 and 1<extents[1]<2.5):
            continue
        point=((lo[0]+hi[0])*.5,lo[1],(lo[2]+hi[2])*.5)
        if all(abs(a-b)<=tolerance for a,b in zip(point,reference)):
            matches.append(order)
    if len(matches)!=1:
        return None
    return [dict(fields[index]) for index in matches[0]]


def named_packet_coordinates(graph, bounds_obj, fields, timeout=45):
    class Region(c.Structure):
        _fields_=[('base',c.c_uint64),('allocation',c.c_uint64),('allocation_protect',c.c_uint32),('alignment',c.c_uint32),
                  ('size',c.c_uint64),('state',c.c_uint32),('protect',c.c_uint32),('kind',c.c_uint32),('padding',c.c_uint32)]
    query=graph.memory.k.VirtualQueryEx
    query.argtypes=[c.c_void_p,c.c_void_p,c.POINTER(Region),c.c_size_t]
    query.restype=c.c_size_t
    targets=[]
    for name in ('ru/rustme/network/gun/LagProbePacketData','ru/rustme/network/movement/MoveTeleportPacketData'):
        entry=graph.schemas.get(name)
        if not entry:
            continue
        numbers={f['name']:f for f in entry['fields'] if f['type']=='D' and not f['access']&8}
        if not {'x','y','z'}<=numbers.keys():
            continue
        targets.append((name,(graph.classes[name]>>3).to_bytes(4,'little'),numbers))
    if not targets:
        return None
    address=0x10000
    deadline=time.monotonic()+timeout
    # Compressed ordinary object pointers in the supported JVM use zero base and shift 3.
    while address<(1<<35) and time.monotonic()<deadline:
        region=Region()
        if not query(graph.memory.handle,address,c.byref(region),c.sizeof(region)):
            break
        next_address=region.base+region.size
        if next_address<=address:
            break
        address=next_address
        if region.state!=0x1000 or region.kind!=0x20000 or region.protect&0x100 or region.protect&0xff in (0,1,0x10):
            continue
        for offset in range(0,region.size,4*1024*1024):
            if time.monotonic()>=deadline:
                return None
            start=region.base+offset
            try:
                data=graph.memory.read(start,min(4*1024*1024,region.size-offset))
            except (OSError,ValueError):
                continue
            for name,pattern,numbers in targets:
                position=data.find(pattern)
                while position>=0:
                    obj=start+position-8
                    if obj>=0x10000 and obj%8==0:
                        try:
                            reference=[graph.number(obj+numbers[axis]['offset'],'<d') for axis in ('x','y','z')]
                            if all(math.isfinite(value) and abs(value)<1e7 for value in reference):
                                values=[graph.number(bounds_obj+field['offset'],'<d') for field in fields]
                                ordered=bind_axes(fields,values,reference)
                                if ordered and graph.name(obj)==name:
                                    graph.memory.validate_start(graph.cache['processStartUtcTicks'])
                                    return {'storage':'native-double','axisAssignment':'validated-against-named-packet',
                                            'fields':ordered,'referenceClass':name,'referenceObject':hex(obj),'referencePosition':reference,
                                            'sampledBounds':[graph.number(bounds_obj+field['offset'],'<d') for field in ordered]}
                        except (OSError,ValueError,struct.error):
                            pass
                    position=data.find(pattern,position+1)
    return None
