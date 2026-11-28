"""Import a user's LUNARIS_UI_V10 config into the current Weaver format."""
import json
from pathlib import Path
import re
import shutil
from datetime import datetime

PROJECT=Path(__file__).resolve().parents[2]
OLD=PROJECT.parent/'weaver-OLD'
runtime=PROJECT/'bin/FreeCum/Release'
sources=list((OLD/'bin').rglob('client.cfg'))
if not sources:raise SystemExit('No old client.cfg found')
source=max(sources,key=lambda p:p.stat().st_mtime_ns)
lines=source.read_text(encoding='utf-8-sig').splitlines()
if len(lines)<12 or not lines[1].startswith('LUNARIS_UI_V10 '):
    raise SystemExit('Unsupported old config format: '+str(source))
keys=[int(v) for v in lines[1].split()[1:]]
if len(keys)!=25 or any(not -2<=v<=255 for v in keys):raise SystemExit('Invalid old key table')
backup=PROJECT/'build'/('config-import-before-'+datetime.now().strftime('%Y%m%d-%H%M%S'))
backup.mkdir(parents=True)
target=runtime/'client.cfg'
shutil.copy2(target,backup/'client.cfg')
shutil.copy2(source,backup/'original-old-client.cfg')
current=target.read_text(encoding='utf-8-sig').splitlines()
parser=(PROJECT/'src/api/managers/config/configManager.cpp').read_text(encoding='utf-8')
supported=set(re.findall(r'tail=="([A-Z][A-Z0-9_]+)"',parser))
tails={line.split()[0]:line for line in current if line.split() and line.split()[0] in supported}
for line in lines[12:]:
    if line.split() and line.split()[0] in supported:tails[line.split()[0]]=line
priority=lines[9].split();item=lines[10].split();freecam=lines[11].split()
tails['WEAVER_AIM_V1']='WEAVER_AIM_V1 '+' '.join(priority[:2])
tails['WEAVER_ITEM_V5']='WEAVER_ITEM_V5 '+item[0]+' '+item[2]
tails['WEAVER_FREECAM_V1']='WEAVER_FREECAM_V1 '+str(keys[15])+' '+freecam[1]
if lines[0].split()[10]=='0':tails['WEAVER_MENU_BLUR_V1']='WEAVER_MENU_BLUR_V1 0'
# The old HUD's persisted layout was introduced after these snapshots. Restore
# its original logical defaults instead of keeping this client's preview positions.
if not any(line.startswith('WEAVER_HUD_POSITIONS_V1 ') for line in lines):
    tails['WEAVER_HUD_POSITIONS_V1']='WEAVER_HUD_POSITIONS_V1 10 10 19 20 10 130 600 420'
tails['WEAVER_HUD_ARRAY_POSITION_V1']='WEAVER_HUD_ARRAY_POSITION_V1 -1 8'
count_match=re.search(r'module_count\s*=\s*(\d+)',(PROJECT/'src/client/ui/Menu/guiState.hpp').read_text())
count=int(count_match[1])
all_keys=keys+[0]*max(0,count-len(keys))
for tag,index in [('WEAVER_WORLDESP_V1',25),('WEAVER_HITSOUND_V2',27),('WEAVER_CROSSHAIR_V1',28),('WEAVER_CHAMS_V2',29),('WEAVER_FASTSHOOT_V1',32)]:
    if tag in tails and index<count:all_keys[index]=int(tails[tag].split()[1])
tails.pop('WEAVER_MODULE_KEYS_V1',None)
tails['WEAVER_MODULE_KEYS_V2']='WEAVER_MODULE_KEYS_V2 '+str(count)+' '+' '.join(map(str,all_keys[:count]))
result=[lines[0],'weaver_UI_V6 '+' '.join(map(str,keys[:15]))]+lines[2:9]+list(tails.values())
target.write_text('\n'.join(result)+'\n',encoding='utf-8')
report=dict(source=str(source),destination=str(target),backup=str(backup),format='LUNARIS_UI_V10 -> weaver_UI_V6',keysImported=len(keys),sections=list(tails))
(backup/'import-report.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps(report,ensure_ascii=False))
