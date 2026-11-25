"""Capture surviving shot/trace objects read-only using the current FieldDump cache."""
import argparse, json, re, struct, time
from pathlib import Path
from schema_index import Memory

def main():
    parser=argparse.ArgumentParser();parser.add_argument('capture',type=Path);args=parser.parse_args()
    cache=json.loads(Path(__file__).with_name('fielddump-classes.json').read_text(encoding='utf-8-sig'))
    classes=dict(zip(cache['names'],(int(v,16) for v in cache['addresses'])))
    memory=Memory(cache['processId']);memory.validate_start(cache['processStartUtcTicks'])
    records=[]
    try:
        for file,kind in [('shot-instances.txt','FireShotPacketData'),('trace-instances.txt','BulletTracePacketData')]:
            path=args.capture/file
            if not path.exists():continue
            klass=classes['ru/rustme/network/gun/'+kind]
            for address in re.findall(r'^\s+(0x[0-9A-Fa-f]+)\s*$',path.read_text(encoding='utf-8-sig'),re.M):
                try:
                    raw=memory.read(int(address,16),0x50)
                    if struct.unpack_from('<I',raw,8)[0]<<3!=klass:continue
                    row=dict(address=address,kind=kind,rawHex=raw.hex())
                    if kind=='FireShotPacketData':
                        row.update(yaw=struct.unpack_from('<f',raw,12)[0],pitch=struct.unpack_from('<f',raw,64)[0])
                        for name,offset in [('revision',16),('streamId',24),('sequence',32),('cadenceSlot',40),('clientElapsedNanos',48)]:row[name]=struct.unpack_from('<q',raw,offset)[0]
                    else:
                        row.update(shooterId=struct.unpack_from('<i',raw,12)[0],origin=struct.unpack_from('<3d',raw,16),shot=struct.unpack_from('<q',raw,40)[0],velocity=struct.unpack_from('<3f',raw,48),gravity=struct.unpack_from('<f',raw,60)[0],friction=struct.unpack_from('<f',raw,64)[0])
                    records.append(row)
                except (ValueError,struct.error):pass
        result=dict(processId=cache['processId'],processStartUtcTicks=cache['processStartUtcTicks'],capturedUnix=time.time(),note='Surviving heap objects only; no proof of send time, direction authority, or successful hit.',objects=records)
        out=args.capture/'shot-snapshots.json';out.write_text(json.dumps(result,indent=2,allow_nan=False),encoding='utf-8')
        print('Saved',len(records),'validated objects:',out)
        for row in sorted((r for r in records if r['kind']=='FireShotPacketData'),key=lambda r:r['clientElapsedNanos'])[-12:]:print(row['address'],'sequence',row['sequence'],'yaw',round(row['yaw'],3),'pitch',round(row['pitch'],3))
    finally:memory.close()
if __name__=='__main__':main()
