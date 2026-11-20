const fs=require('fs'),path=require('path');
const root=process.argv[2]||fs.readFileSync(path.join(__dirname,'../../packet-capture-current.txt'),'utf8').trim();
const bytes=fs.readFileSync(path.join(root,'outgoing-packets.bin'));
if(bytes.toString('ascii',0,8)!=='WPKT0001')throw Error('Invalid capture header');
const groups=new Map(),matches=new Map(),angles=new Set();let count=0,offset=12;
const angleNames=['yaw420','yaw440','pitch768','yaw776','pitch780','yaw796'];
while(offset+52<=bytes.length){
 const api=bytes.readUInt32LE(offset+16),length=bytes.readUInt32LE(offset+20),size=bytes.readUInt32LE(offset+24);
 if(size>2048)throw Error('Invalid captured length');if(offset+52+size>bytes.length)break;
 const values=Array.from({length:6},(_,i)=>bytes.readFloatLE(offset+28+i*4));
 const data=bytes.subarray(offset+52,offset+52+size),key=api+':'+length;
 if(!groups.has(key))groups.set(key,{api,length,count:0,sockets:new Set(),firstBytes:new Set(),entropy:0});
 const group=groups.get(key);group.count++;group.sockets.add(bytes.readBigUInt64LE(offset+8).toString());if(size)group.firstBytes.add(data[0]);
 const frequencies=new Map();for(const b of data.subarray(0,256))frequencies.set(b,(frequencies.get(b)||0)+1);let entropy=0;const used=Math.min(size,256);for(const n of frequencies.values()){const p=n/used;entropy-=p*Math.log2(p);}group.entropy+=entropy;
 for(let index=0;index<values.length;index++){
  const value=values[index];if(!Number.isFinite(value)||Math.abs(value)<.01||Math.abs(value)>100000)continue;
  angles.add(angleNames[index]+':'+value.toFixed(2));
  const needles=[];
  for(const [kind,number]of [['deg',value],['rad',value*Math.PI/180]])for(const endian of ['LE','BE']){const b=Buffer.alloc(4);b['writeFloat'+endian](number);needles.push({kind:kind+'-f32'+endian,data:b});}
  for(const endian of ['LE','BE']){const b=Buffer.alloc(8);b['writeDouble'+endian](value);needles.push({kind:'deg-f64'+endian,data:b});}
  for(const needle of needles){let at=0;while((at=data.indexOf(needle.data,at))>=0){const id=[key,needle.kind,at,index].join(':');if(!matches.has(id))matches.set(id,{api,length,encoding:needle.kind,offset:at,angle:angleNames[index],count:0,distinct:new Set()});const match=matches.get(id);match.count++;match.distinct.add(value.toFixed(3));at+=needle.data.length;}}
 }
 count++;offset+=52+size;
}
const summary={records:count,unparsedTail:bytes.length-offset,angleValues:angles.size,groups:[...groups.values()].map(g=>({...g,sockets:[...g.sockets],firstBytes:[...g.firstBytes].slice(0,12),entropy:g.entropy/g.count})).sort((a,b)=>b.count-a.count),matches:[...matches.values()].filter(m=>m.count>=3).map(m=>({...m,distinctValues:m.distinct.size,distinct:undefined})).sort((a,b)=>b.distinctValues-a.distinctValues||b.count-a.count)};
fs.writeFileSync(path.join(root,'analysis.json'),JSON.stringify(summary,null,2));
console.log(JSON.stringify({...summary,groups:summary.groups.slice(0,20),matches:summary.matches.slice(0,35)},null,2));
