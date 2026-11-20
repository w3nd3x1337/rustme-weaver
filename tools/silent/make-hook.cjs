const fs=require('fs'),path=require('path');
const pool=[],indices=new Map();
const u2=n=>Buffer.from([n>>>8,n&255]);
const u4=n=>Buffer.from([n>>>24,(n>>>16)&255,(n>>>8)&255,n&255]);
const add=(key,data)=>{if(indices.has(key))return indices.get(key);pool.push(data);indices.set(key,pool.length);return pool.length;};
const utf=s=>add('u:'+s,Buffer.concat([Buffer.from([1]),u2(Buffer.byteLength(s)),Buffer.from(s)]));
const klass=s=>add('c:'+s,Buffer.concat([Buffer.from([7]),u2(utf(s))]));
const nt=(n,d)=>add('n:'+n+d,Buffer.concat([Buffer.from([12]),u2(utf(n)),u2(utf(d))]));
const method=(c,n,d)=>add('m:'+c+n+d,Buffer.concat([Buffer.from([10]),u2(klass(c)),u2(nt(n,d))]));
const self='weaver/bridge/OutboundHookV1',parent='io/netty/channel/ChannelOutboundHandlerAdapter';
const thisClass=klass(self),superClass=klass(parent),codeName=utf('Code');
const routeDescriptor='(Lio/netty/channel/ChannelHandlerContext;Ljava/lang/Object;)Ljava/lang/Object;';
const writeDescriptor='(Lio/netty/channel/ChannelHandlerContext;Ljava/lang/Object;Lio/netty/channel/ChannelPromise;)V';
const parentConstructor=method(parent,'<init>','()V'),route=method(self,'route',routeDescriptor),parentWrite=method(parent,'write',writeDescriptor);
function member(access,name,descriptor,code,stack,locals){
 const head=[u2(access),u2(utf(name)),u2(utf(descriptor))];
 if(!code)return Buffer.concat([...head,u2(0)]);
 const body=Buffer.concat([u2(stack),u2(locals),u4(code.length),code,u2(0),u2(0)]);
 return Buffer.concat([...head,u2(1),u2(codeName),u4(body.length),body]);
}
const members=[member(1,'<init>','()V',Buffer.concat([Buffer.from([0x2a,0xb7]),u2(parentConstructor),Buffer.from([0xb1])]),1,1),member(0x109,'route',routeDescriptor),member(1,'write',writeDescriptor,Buffer.concat([Buffer.from([0x2a,0x2b,0x2b,0x2c,0xb8]),u2(route),Buffer.from([0x2d,0xb7]),u2(parentWrite),Buffer.from([0xb1])]),4,4)];
const bytes=Buffer.concat([Buffer.from('cafebabe','hex'),u2(0),u2(52),u2(pool.length+1),...pool,u2(0x31),u2(thisClass),u2(superClass),u2(0),u2(0),u2(members.length),...members,u2(0)]);
fs.writeFileSync(path.join(__dirname,'OutboundHookV1.class'),bytes);
fs.writeFileSync(path.join(__dirname,'outbound-hook.hpp'),'#pragma once\ninline constexpr unsigned char outbound_hook_bytes[]{'+Array.from(bytes).map(n=>'0x'+n.toString(16).padStart(2,'0')).join(',')+'};\n');
console.log(bytes.length);
