exec(open('tools/binding/inspect_world_current.py',encoding='utf-8-sig').read().split('result=[]')[0]+'result=[]')
src=open('tools/binding/inspect_enemy_items.py',encoding='utf-8-sig').read();exec(src[src.index('def text('):src.index('try:\n    root')])
import math
local=l.ref(mc,'double');b=l.bounds(l.ref(l.ref(local,'$rm$refs$b1199f0c'),'$r$51204d8b'));print('LOCAL',b)
for o in l.array_list(l.ref(world,'new')):
 box=l.bounds(l.ref(l.ref(o,'$rm$refs$b1199f0c'),'$r$51204d8b'));dist=math.dist(box[:3],b[:3])
 if dist>20 or o==local:continue
 print('NEAR',l.name(o),hex(o),round(dist,1),box)
 for field in ('p','q','class','assert'):
  try:
   for stack in seq(l.ref(o,field)):
    if l.name(stack)=='rustme/85717129654' and tags(stack):print(' SLOT',field,tags(stack))
  except ValueError:pass
 watcher=l.ref(l.ref(o,'$rm$refs$910f0f5c'),'$r$8abe2151');table=l.ref(l.ref(watcher,'boolean'),'table')
 for j in range(l.number(table+12)):
  node=l.number(table+16+4*j)<<3
  while node:
   key=l.ref(node,'key');entry=l.ref(node,'value');v=l.ref(entry,'assert');kind=l.name(v)
   if kind=='java/lang/String':print(' TEXT',l.scalar(key,'value','<i'),text(v))
   if kind=='rustme/85717129654':print(' STACK',l.scalar(key,'value','<i'),tags(v))
   node=l.ref(node,'next')
l.memory.close()
