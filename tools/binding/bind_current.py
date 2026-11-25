import argparse
import json
import re
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path
from current_layout import Layout
from schema_index import schema

ROOT = Path(__file__).resolve().parent
PROJECT = ROOT.parent.parent
ROLES = {
    'minecraftKlass': 'rustme/115189367452185',
    'entityBaseKlass': 'rustme/6155483760676',
    'boundsKlass': 'rustme/5638180106',
    'renderManagerKlass': 'rustme/4161620623355',
    'cameraKlass': 'rustme/623319854784350',
    'appKlass': 'rustme/409829636471',
    'worldBaseKlass': 'rustme/76964750204989',
    'arrayListKlass': 'java/util/ArrayList',
    'directFloatBufferKlass': 'java/nio/DirectFloatBufferU',
    'directIntBufferKlass': 'java/nio/DirectIntBufferU',
    'stringKlass': 'java/lang/String',
    'profileKlass': 'com/mojang/authlib/GameProfile',
    'settingsKlass': 'ru/rustme/settings/Settings',
    'mainSettingsKlass': 'ru/rustme/settings/data/MainSettingsCategory',
    'generalSettingsKlass': 'ru/rustme/settings/data/GeneralSettingsCategory',
    'floatNodeKlass': 'ru/rustme/settings/FloatNode',
    'booleanNodeKlass': 'ru/rustme/settings/BooleanNode',
    'boxedFloatKlass': 'java/lang/Float',
    'boxedBooleanKlass': 'java/lang/Boolean',
    'fireProfileKlass': 'ru/rustme/network/gun/FireProfilePacketData',
    'networkInfoKlass': 'rustme/15639941708',
    'metabolismKlass': 'ru/rustme/network/metabolism/MetabolismStorage',
    'metabolismStateKlass': 'rustme/41183903339216',
    'layoutRootKlass': 'rustme/33226903832',
    'layoutRootOwnerKlass': 'rustme/48826693146',
    'guiScreenKlass': 'rustme/5052367789',
    'keyCategoryKlass': 'ru/rustme/settings/data/KeyBindingsCategory',
    'keyNodeKlass': 'ru/rustme/settings/KeyBindNode',
    'keyBindingKlass': 'rustme/3128097051619',
    'timerKlass': 'rustme/872466050942650',
    'itemStackKlass': 'rustme/85717129654',
    'nbtCompoundKlass': 'rustme/7428347748589',
    'nbtMapKlass': 'it/unimi/dsi/fastutil/objects/Object2ObjectOpenHashMap',
    'hitMarkerKlass': 'rustme/7147453959369',
    'hitOwnerKlass': 'rustme/2818584534576',
}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--pid', type=int, required=True)
    parser.add_argument('--snapshot', type=Path)
    args = parser.parse_args()
    if args.snapshot is None:
        subprocess.run([str(ROOT / 'FieldDump.exe'), 'java/lang/Object', '--pid', str(args.pid), '--refresh'], cwd=PROJECT, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        capture = ROOT / 'captures' / ('bind-' + datetime.now(timezone.utc).strftime('%Y%m%d-%H%M%S-%f') + '-' + str(args.pid))
        subprocess.run([sys.executable, str(ROOT / 'dump_live_offsets.py'), '--out', str(capture)], cwd=PROJECT, check=True, stdout=subprocess.PIPE)
        args.snapshot = capture / 'offsets.json'
    layout = Layout(args.snapshot)
    try:
        if layout.data['processId'] != args.pid:
            raise ValueError('Wrong process snapshot')
        if 'rustme/3986073563' in layout.classes:
            layout.memory.close()
            destination=PROJECT/'build/current-plain-session'
            subprocess.run([sys.executable,str(ROOT/'bind_plain_current.py'),'--snapshot',str(args.snapshot),'--out',str(destination),'--print-session'],cwd=PROJECT,check=True)
            subprocess.run([sys.executable,str(ROOT/'export_icons_plain.py'),'--snapshot',str(args.snapshot),'--out',str(ROOT/'icons.txt')],cwd=PROJECT,check=True,stdout=sys.stderr)
            return
        if 'rustme/5239366893720' in layout.classes and ROLES['minecraftKlass'] not in layout.classes:
            layout.memory.close()
            subprocess.run([sys.executable,str(ROOT/'bind_update.py'),'--pid',str(args.pid),'--snapshot',str(args.snapshot)],cwd=PROJECT,check=True)
            return
        missing = [name for name in ROLES.values() if name not in layout.classes]
        if missing:
            raise ValueError('Required classes missing: ' + ', '.join(missing))
        root = layout.classes[ROLES['layoutRootKlass']]
        root_mirror = layout.memory.q(layout.memory.q(root + 0x70))
        field = next(f for f in layout.schemas[ROLES['layoutRootKlass']]['fields'] if f['name'] == 'else' and f['access'] & 8)
        owner = layout.number(root_mirror + field['offset']) << 3
        mc = layout.ref(owner, 'implements')
        if layout.name(mc) != ROLES['minecraftKlass']:
            raise ValueError('Minecraft root identity mismatch')
        local = layout.ref(mc, 'double')
        holder = layout.ref(mc, '$rm$refs$f7d2ee46')
        world = layout.ref(holder, '$r$f5e94089')
        if not local or not world:
            raise ValueError('Р’РѕР№РґРёС‚Рµ РІ РёРіСЂРѕРІРѕР№ РјРёСЂ Рё РїРѕРІС‚РѕСЂРёС‚Рµ Р·Р°РїСѓСЃРє')
        if layout.ref(layout.ref(local, '$rm$refs$e5d0c951'), '$r$ab2d4512') != world:
            raise ValueError('Local player/world mismatch')
        bounds = layout.ref(layout.ref(local, '$rm$refs$b1199f0c'), '$r$51204d8b')
        box = layout.bounds(bounds)
        if not all(0 < box[i + 3] - box[i] < 10 for i in range(3)):
            raise ValueError('Decoded local AABB invalid')
        players = layout.array_list(layout.ref(world, 'native'))
        if local not in players:
            raise ValueError('Local player missing from world player list')
        # Enum may be omitted by a snapshot taken before the first hit.
        enum_name='java/lang/Enum'
        if enum_name not in layout.schemas and enum_name in layout.classes:
            enum_class=layout.classes[enum_name]
            decoded=schema(layout.memory,enum_class)
            if not decoded:
                # Bootstrap injected fields use VM symbols absent from the CP.
                output=subprocess.check_output([str(ROOT/'FieldDump.exe'),'--pid',str(args.pid),enum_name],text=True,encoding='utf-8',errors='replace')
                match=re.search(r'0x([0-9A-Fa-f]+)\s+Ljava/lang/String;\s+name\s*$',output,re.MULTILINE)
                if match:decoded={'fields':[{'name':'name','type':'Ljava/lang/String;','offset':int(match.group(1),16),'access':0}]}
            if decoded:
                decoded.update(name=enum_name,klass=hex(enum_class),superKlass=hex(layout.memory.q(enum_class+0x50)))
                layout.schemas[enum_name]=decoded
        source = (PROJECT / 'src/client/game/game.cpp').read_text(encoding='utf-8-sig')
        keys = set(re.findall(r'number\("([^"]+)"\)', source))
        config = {key: '0x0' for key in keys}
        config.update({key: hex(layout.classes[name]) for key, name in ROLES.items()})
        config.update(processId=args.pid, processStartUtcTicks=layout.data['processStartUtcTicks'],
                      klassBase='0x0', klassShift=3, oopShift=3,
                      arrayListSize=16, arrayListData=20, layoutVersion=20261122,
                      layoutRootStaticOffset=field['offset'],
                      sourceDump=str(args.snapshot.resolve()),
                      liveFields=';'.join(f"{int(cl['klass'],16)},{f['offset']},{f['name']}" for cl in layout.schemas.values() for f in cl['fields'] if re.fullmatch(r'[A-Za-z0-9_$]+', f['name'])),
                      liveRefs=';'.join(f"{int(cl['klass'],16)},{f['offset']}" for cl in layout.schemas.values() for f in cl['fields'] if not f['access'] & 8 and f['type'].startswith('L')))
        optional = {}
        for role, target in [('fireHolderKlass', ROLES['fireProfileKlass']), ('metabolismHolderKlass', ROLES['metabolismStateKlass'])]:
            candidates = []
            for name, cl in layout.schemas.items():
                for f in cl['fields']:
                    if f['type'].startswith('L') and f['access'] & 8:
                        try:
                            mirror = layout.memory.q(layout.memory.q(layout.classes[name] + 0x70))
                            obj = layout.number(mirror + f['offset']) << 3
                            if (obj and layout.name(obj) == target) or (not obj and f['type'] == 'L' + target + ';'):
                                candidates.append((name, f['name']))
                        except ValueError:
                            pass
            if len(candidates) == 1:
                name, field_name = candidates[0]
                config[role] = hex(layout.classes[name])
                optional[role + 'Field'] = field_name
        config.update(optional)
        layout.memory.validate_start(layout.data['processStartUtcTicks'])
        icon_session = args.snapshot.parent / 'icon-session.json'
        icon_session.write_text(json.dumps(config, ensure_ascii=False), encoding='utf-8')
        exported = subprocess.run([sys.executable, str(ROOT / 'export_current_icons.py'), '--session', str(icon_session)], cwd=PROJECT, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        if exported.returncode:
            (ROOT / 'icons.txt').write_text(f"WEAVER_ICONS 2 {args.pid} {layout.data['processStartUtcTicks']}\n", encoding='utf-8')
        print(json.dumps(config, ensure_ascii=False))
    finally:
        layout.memory.close()


if __name__ == '__main__':
    main()
