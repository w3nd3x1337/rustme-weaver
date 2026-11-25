exec(open('tools/binding/inspect_world_current.py',encoding='utf-8-sig').read().split('result=[]')[0]+'result=[]')
import time
src=open('tools/binding/inspect_enemy_items.py',encoding='utf-8-sig').read();exec(src[src.index('def text('):src.index('try:\n    root')])
last=None;rows=[]
try:
 for _ in range(2400):
  try:
   manager=l.ref(l.ref(mc,'$rm$refs$ac5992ee'),'$r$20138055')
   owner=next(o for o in l.array_list(l.ref(manager,'boolean')) if o and l.name(o)=='rustme/2818584534576')
   marker=l.ref(owner,'char');kind=l.ref(marker,'throw')
   row={'begin':l.scalar(marker,'throws','<Q'),'end':l.scalar(marker,'c','<Q'),'kind':l.name(kind),'enum':text(l.ref(kind,'name')) if kind else ''}
   if row!=last:print(json.dumps(row,ensure_ascii=True),flush=True);rows.append(row);last=row
  except (ValueError,StopIteration) as e:pass
  time.sleep(.025)
finally:
 l.memory.close();open('build/hitsound-trace.json','w').write(json.dumps(rows,indent=2))
