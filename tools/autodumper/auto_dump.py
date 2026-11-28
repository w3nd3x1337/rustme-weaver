import argparse
import collections
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time
from datetime import datetime, timezone

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent.parent
BINDING = PROJECT / 'tools/binding'
sys.path.insert(0, str(BINDING))


def read_json(path):
    return json.loads(Path(path).read_text(encoding='utf-8-sig'))


def json_bytes(value):
    return (json.dumps(value, ensure_ascii=False, indent=2) + '\n').encode('utf-8')


def read_base_session():
    for path in (PROJECT / 'bin/FreeCum/Release/session.json',
                 PROJECT / 'src/client/game/generated/session.json'):
        if path.exists():
            return read_json(path)
    profiles = sorted((HERE / 'profiles').glob('native-*.json'), key=lambda path: path.stat().st_mtime, reverse=True)
    for path in profiles:
        try:
            profile = read_json(path)
            session = profile.get('session') if isinstance(profile, dict) else None
            if isinstance(session, dict) and session.get('minecraftKlass') and session.get('entityBaseKlass'):
                return session
        except (ValueError, OSError):
            continue
    raise ValueError('Нет базового session.json для автоматического поиска ролей. Загрузи игровой мир и повтори запуск.')


def class_signatures(classes):
    result = []
    for cl in sorted(classes, key=lambda row: row['name']):
        fields = sorted(cl['fields'], key=lambda row: (row['offset'], row['name']))
        shape = sorted((re.sub(r'Lrustme/[^;]+;', 'Lrustme/*;', f['type']), f['access'] & 8) for f in fields)
        exact = [(f['name'], f['type'], f['offset'], f['access'] & 8) for f in fields]
        result.append({'name': cl['name'], 'klass': cl['klass'], 'superKlass': cl['superKlass'],
                       'shapeSha256': hashlib.sha256(json_bytes(shape)).hexdigest(),
                       'layoutSha256': hashlib.sha256(json_bytes(exact)).hexdigest(), 'fields': fields})
    counts = collections.Counter(row['shapeSha256'] for row in result)
    for row in result:
        row['shapeUnique'] = counts[row['shapeSha256']] == 1
    return result


def generate_header(classes, schema_id):
    rows = ['#pragma once', 'namespace weaver_autodump {',
            'struct Field { const char* owner; const char* name; const char* signature; unsigned offset; unsigned access; };',
            'inline constexpr const char* schema_id = ' + json.dumps(schema_id) + ';',
            'inline constexpr Field fields[] = {']
    for cl in classes:
        if not cl['name'].startswith(('rustme/', 'ru/rustme/')):
            continue
        for f in cl['fields']:
            if not re.fullmatch(r'[A-Za-z0-9_$]+', f['name']):
                continue
            strings = ','.join(json.dumps(s, ensure_ascii=True) for s in (cl['name'], f['name'], f['type']))
            rows.append('{' + strings + f",{f['offset']}u,{f['access']}u" + '},')
    if len(rows) == 5:
        raise ValueError('Дамп не содержит полей RustMe')
    rows.extend(['};', '}', ''])
    return '\n'.join(rows).encode('utf-8')


def publish(changes, backup, validate):
    backup.mkdir(parents=True, exist_ok=False)
    originals = {}
    committed = []
    for target, payload in changes.items():
        target = Path(target)
        target.resolve().relative_to(PROJECT.resolve())
        originals[target] = target.read_bytes() if target.exists() else None
        if originals[target] is not None:
            saved = backup / target.relative_to(PROJECT)
            saved.parent.mkdir(parents=True, exist_ok=True)
            saved.write_bytes(originals[target])
    (backup / 'manifest.json').write_bytes(json_bytes({str(p.relative_to(PROJECT)): data is not None for p, data in originals.items()}))
    try:
        validate()
        for target, payload in changes.items():
            target = Path(target)
            target.parent.mkdir(parents=True, exist_ok=True)
            temporary = target.with_name(target.name + '.autodump-tmp')
            temporary.write_bytes(payload)
            os.replace(temporary, target)
            committed.append(target)
        validate()
    except BaseException:
        for target in reversed(committed):
            if originals[target] is None:
                target.unlink(missing_ok=True)
            else:
                target.write_bytes(originals[target])
        raise


def command(args, run, label, timeout=900):
    path = run / (label + '.log')
    print(label, flush=True)
    with path.open('wb') as log:
        result = subprocess.run([str(a) for a in args], cwd=PROJECT, stdout=log, stderr=subprocess.STDOUT, timeout=timeout)
    if result.returncode:
        tail = path.read_text(encoding='utf-8-sig', errors='replace')[-2500:]
        raise RuntimeError(label + ': ' + tail)
    return path


def discover_process(explicit):
    script = "@(Get-Process -Name rustme -ErrorAction SilentlyContinue | Where-Object { @($_.Modules | Where-Object {$_.ModuleName -ieq 'jvm.dll'}).Count -eq 1 } | ForEach-Object { @{pid=$_.Id; ticks=[string]$_.StartTime.ToUniversalTime().Ticks; title=$_.MainWindowTitle} }) | ConvertTo-Json -Compress"
    output = subprocess.check_output(['powershell.exe', '-NoProfile', '-Command', script], encoding='utf-8-sig', errors='replace')
    candidates = json.loads(output) if output.strip() else []
    if isinstance(candidates, dict):
        candidates = [candidates]
    if explicit:
        candidates = [row for row in candidates if row['pid'] == explicit]
    if len(candidates) != 1:
        raise ValueError('Нужен один запущенный игровой процесс RustMe с JVM. Найдено: ' + str(len(candidates)))
    return candidates[0]


def validate_session(session, snapshot):
    if (int(session['processId']), str(session['processStartUtcTicks'])) != (int(snapshot['processId']), str(snapshot['processStartUtcTicks'])):
        raise ValueError('Привязка относится к другой сессии игры')
    addresses = {int(cl['klass'], 16) for cl in snapshot['classes'] + snapshot.get('unresolvedClasses', [])}
    for key in ('minecraftKlass', 'entityBaseKlass', 'boundsKlass', 'renderManagerKlass', 'layoutRootKlass', 'layoutRootOwnerKlass'):
        if int(str(session[key]), 0) not in addresses:
            raise ValueError('Не подтверждён обязательный класс: ' + key)
    if not session.get('liveFields') or not session.get('liveRefs'):
        raise ValueError('Привязчик не вернул таблицу полей')
    for row in session['liveFields'].split(';'):
        owner, offset, name = row.split(',', 2)
        if int(owner) not in addresses or not 0 <= int(offset) <= 0x100000 or not re.fullmatch(r'[A-Za-z0-9_$]+', name):
            raise ValueError('Недопустимое поле в привязке: ' + row)


def find_read_probe():
    candidates = [PROJECT / 'bin/FreeCum/Release/ReadProbe.exe',
                  PROJECT / 'build/font-validation-bin/Release/ReadProbe.exe']
    candidates.extend(sorted((PROJECT / 'bin').glob('*/Release/ReadProbe.exe')))
    for candidate in candidates:
        if candidate.exists():
            return candidate
    return candidates[0]


def check_native(native, cache, run):
    from jvm_layout import session_metadata
    native.update(session_metadata(cache))
    probe = find_read_probe()
    if not probe.exists():
        raise ValueError('Отсутствует ReadProbe.exe из сборки клиента')
    check = run / 'native-check'
    check.mkdir(exist_ok=True)
    (check / 'session.json').write_bytes(json_bytes(native))
    command([probe, check, cache['processId']], run, '03-native-read-check', 60)
    print('Native-профиль подтверждён чтением камеры, ввода и списка игроков.', flush=True)


def bind(snapshot_path, run):
    data = read_json(snapshot_path)
    cache = read_json(BINDING / 'fielddump-classes.json')
    from native_binding import bind_profile
    try:
        native = bind_profile(data, cache, HERE / 'profiles')
    except (ValueError, KeyError) as error:
        print('Семантика сохранённого профиля изменилась: ' + str(error), flush=True)
        native = None
    if native is not None:
        snapshot_path.write_bytes(json_bytes(data))
        check_native(native, cache, run)
        return native
    names = set(cache['names'])
    if 'rustme/14919954431' in names:
        command([sys.executable, BINDING / 'bind_20261124.py', '--snapshot', snapshot_path, '--out', run / 'binding'], run, '03-bind')
        return read_json(run / 'binding/session.json')
    if not names.intersection({'rustme/3986073563', 'rustme/5239366893720', 'rustme/115189367452185'}):
        from auto_profile import discover
        from schema_index import Memory
        print('Профиль неизвестен. Автоматически определяю роли по структурам и живым ссылкам...', flush=True)
        cache = read_json(BINDING / 'fielddump-classes.json')
        baseline = read_json(PROJECT / 'src/client/game/generated/classes.json')
        base_session = read_base_session()
        report = discover(data, cache, baseline, base_session)
        report_path = run / 'discovered-profile.json'
        report_path.write_bytes(json_bytes(report))
        from native_discovery import build
        from native_binding import make_profile
        native, evidence = build(data, cache, report, baseline, base_session)
        check_native(native, cache, run)
        report.update(status='native-core-bound', sourcePublicationAllowed=True,
                      validatedFeatures=['camera','player-bounds','player-names','settings','metabolism'],
                      moduleMigrationComplete=False)
        report_path.write_bytes(json_bytes(report))
        (run / 'native-evidence.json').write_bytes(json_bytes(evidence))
        snapshot_path.write_bytes(json_bytes(data))
        memory = Memory(data['processId'])
        try:
            memory.validate_start(data['processStartUtcTicks'])
            profile_name = hashlib.sha256(json_bytes(class_signatures(data['classes']))).hexdigest()[:16]
            publish({PROJECT / 'src/client/game/generated/discovered-profile.json': json_bytes(report),
                     HERE / 'profiles' / ('native-' + profile_name + '.json'): json_bytes(make_profile(native, data))},
                    run / 'discovery-backup', lambda: memory.validate_start(data['processStartUtcTicks']))
        finally:
            memory.close()
        confirmed = [key for key, value in report['roles'].items() if value.get('status') == 'live-validated']
        print('Подтверждено ролей: ' + str(len(confirmed)) + '. Отчёт в исходниках: src/client/game/generated/discovered-profile.json', flush=True)
        return native
    output = command([sys.executable, BINDING / 'bind_current.py', '--pid', data['processId'], '--snapshot', snapshot_path], run, '03-bind')
    for line in reversed(output.read_text(encoding='utf-8-sig', errors='replace').splitlines()):
        try:
            candidate = json.loads(line)
            if isinstance(candidate, dict) and 'liveFields' in candidate:
                return candidate
        except ValueError:
            pass
    raise ValueError('Привязчик не вернул session.json; см. 03-bind.log')


def complete_bound_classes(session, snapshot, run):
    from schema_index import Memory
    known = {int(cl['klass'], 16) for cl in snapshot['classes']}
    needed = {int(row.split(',', 1)[0]) for row in session['liveFields'].split(';')} - known
    unresolved = []
    memory = Memory(snapshot['processId'])
    try:
        memory.validate_start(snapshot['processStartUtcTicks'])
        for cl in snapshot['unresolvedClasses']:
            if int(cl['klass'], 16) not in needed:
                unresolved.append(cl)
                continue
            output = command([BINDING / 'FieldDump.exe', cl['name'], '--pid', snapshot['processId'], '--all'], run, '04-extra-' + str(len(snapshot['classes'])))
            fields = []
            for line in output.read_text(encoding='utf-8-sig', errors='replace').splitlines():
                match = re.fullmatch(r'\s*(s)?\s+0x([0-9A-Fa-f]+)\s+(\S+)\s+([A-Za-z0-9_$]+)(?:\s+.*)?', line)
                if match:
                    fields.append({'name': match[4], 'type': match[3], 'offset': int(match[2], 16), 'access': 8 if match[1] else 0})
            if fields:
                snapshot['classes'].append({'name': cl['name'], 'klass': cl['klass'],
                                            'superKlass': hex(memory.q(int(cl['klass'], 16) + memory.super_offset)), 'fields': fields})
            else:
                unresolved.append(cl)
        memory.validate_start(snapshot['processStartUtcTicks'])
    finally:
        memory.close()
    snapshot['unresolvedClasses'] = unresolved
    snapshot['unresolvedClassCount'] = len(unresolved)
    snapshot['decodedClasses'] = len(snapshot['classes'])
    snapshot['fieldCount'] = sum(len(cl['fields']) for cl in snapshot['classes'])


class LayoutMismatch(ValueError):
    pass


class MissingRole(LayoutMismatch):
    pass


def verify_or_refresh(cache, run, refresh):
    try:
        return try_previous_layout(cache, run), cache
    except MissingRole:
        removed=False
        try:
            previous=read_json(PROJECT/'src/client/game/generated/classes.json')
            session=read_json(PROJECT/'bin/FreeCum/Release/session.json')
            old={int(cl['klass'],16):cl['name'] for cl in previous}
            core={old.get(int(str(session.get(key,'0x0')),0)) for key in ('minecraftKlass','entityBaseKlass','boundsKlass','renderManagerKlass','layoutRootKlass')}-{None}
            removed=len(core-set(cache['names']))>=2
        except (OSError,ValueError,KeyError):pass
        if removed:raise
        # A fresh scan cannot restore classes removed by a complete rename.
        # Avoid repeating that scan on every failed bind of the same update.
        cache_file=BINDING/'fielddump-classes.json'
        if cache_file.exists() and time.time()-cache_file.stat().st_mtime<180:
            raise
        print('Класс отсутствует в кэше. Обновляю список после загрузки мира перед выводом о несовместимости.', flush=True)
        current = refresh()
        return try_previous_layout(current, run), current


def field_identity(fields):
    return sorted((f['name'], f['type'], int(f['offset']), int(f['access']) & 8) for f in fields)


def previous_capture(cache):
    current = dict(zip(cache['names'], (int(value, 16) for value in cache['addresses'])))
    for directory in sorted((HERE / 'runs').iterdir(), key=lambda path: path.stat().st_mtime, reverse=True)[:16]:
        for path in (directory / 'dump/offsets.json', directory / 'offsets.json'):
            if not path.exists():
                continue
            try:
                data = read_json(path)
                if (data['processId'], str(data['processStartUtcTicks'])) != (cache['processId'], str(cache['processStartUtcTicks'])):
                    continue
                captured = {cl['name']: int(cl['klass'], 16) for cl in data['classes'] + data.get('unresolvedClasses', [])}
                if current == captured:
                    return path
            except (ValueError, KeyError, OSError):
                continue
    return None


def try_previous_layout(cache, run):
    from schema_index import Memory, schema
    previous_file = PROJECT / 'src/client/game/generated/classes.json'
    session_file = PROJECT / 'bin/FreeCum/Release/session.json'
    if not previous_file.exists() or not session_file.exists():
        raise LayoutMismatch('Нет сохранённой схемы')
    previous = read_json(previous_file)
    session = read_json(session_file)
    old_names = {int(cl['klass'], 16): cl['name'] for cl in previous}
    current = dict(zip(cache['names'], cache['addresses']))
    for key in ('minecraftKlass', 'entityBaseKlass', 'boundsKlass', 'renderManagerKlass', 'layoutRootKlass', 'layoutRootOwnerKlass'):
        name = old_names.get(int(str(session.get(key, '0x0')), 0))
        if not name or name not in current:
            raise MissingRole('Не найден прежний класс роли ' + key + ': ' + str(name))
    classes = []
    memory = Memory(cache['processId'])
    try:
        memory.validate_start(cache['processStartUtcTicks'])
        for cl in previous:
            name = cl['name']
            if name not in current:
                continue
            klass = int(current[name], 16)
            if cl['fields']:
                decoded = schema(memory, klass)
                if decoded is None:
                    decoded = schema(memory, klass, 65536)
                if decoded is None:
                    # A protected stream is inconclusive, not proof of changed offsets.
                    output = command([BINDING / 'FieldDump.exe', name, '--pid', cache['processId'], '--all'], run, 'verify-' + str(len(classes)))
                    fields = []
                    for line in output.read_text(encoding='utf-8-sig', errors='replace').splitlines():
                        match = re.fullmatch(r'\s*(s)?\s+0x([0-9A-Fa-f]+)\s+(\S+)\s+([A-Za-z0-9_$]+)(?:\s+.*)?', line)
                        if match:
                            fields.append({'name': match[4], 'type': match[3], 'offset': int(match[2], 16), 'access': 8 if match[1] else 0})
                    if not fields:
                        raise RuntimeError('Не удалось проверить прежние оффсеты класса ' + name + '; полный дамп автоматически не запускается при ошибке чтения')
                    decoded = {'fields': fields}
                if field_identity(decoded['fields']) != field_identity(cl['fields']) and name.startswith(('rustme/','ru/rustme/','net/minecraft/','com/mojang/','java/util/','java/nio/','it/unimi/')):
                    raise LayoutMismatch('Изменились поля или оффсеты класса ' + name)
                cl=dict(cl,fields=decoded['fields'])
            classes.append(dict(cl, klass=current[name], superKlass=hex(memory.q(klass + memory.super_offset))))
        # The core can stay compatible while the JVM loads hit effects/enums.
        known={cl['name'] for cl in classes};unresolved=[]
        for name,address in current.items():
            if name in known:continue
            klass=int(address,16)
            try:
                count=int.from_bytes(memory.read(memory.q(klass+memory.field_status_offset),4),'little')
                decoded={'fields':[]} if count==0 else schema(memory,klass)
                if decoded is None:decoded=schema(memory,klass,65536)
                if decoded is None:raise ValueError('Field stream unavailable')
                classes.append(dict(name=name,klass=address,superKlass=hex(memory.q(klass+memory.super_offset)),fields=decoded['fields']))
            except (ValueError,OSError):unresolved.append(dict(name=name,klass=address,reason='Field stream unavailable'))
        memory.validate_start(cache['processStartUtcTicks'])
    finally:memory.close()
    snapshot = {'processId': cache['processId'], 'processStartUtcTicks': cache['processStartUtcTicks'],
                'classes': classes, 'unresolvedClasses': unresolved, 'loadedClasses': len(current),
                'decodedClasses': len(classes), 'fieldCount': sum(len(cl['fields']) for cl in classes), 'unresolvedClassCount': len(unresolved)}
    path = run / 'validated-previous-offsets.json'
    path.write_bytes(json_bytes(snapshot))
    return path


def run_dump(args, run):
    from schema_index import Memory
    target = discover_process(args.pid)
    print('RustMe PID: ' + str(target['pid']), flush=True)
    cache_file = BINDING / 'fielddump-classes.json'
    if args.ensure and cache_file.exists():
        existing = read_json(cache_file)
        if (existing.get('processId'), str(existing.get('processStartUtcTicks'))) == (target['pid'], target['ticks']):
            args.reuse_cache = True
            session_file=PROJECT/'bin/FreeCum/Release/session.json'
            if session_file.exists() and time.time()-cache_file.stat().st_mtime>60:
                previous_session=read_json(session_file)
                modules=previous_session.get('moduleBindings',{})
                pending=any(modules.get(key,{}).get('status') in ('unavailable','pending') for key in ('no-recoil','skins','held-items','hit-feedback'))
                if pending:
                    print('Обновляю список JVM-классов: часть модулей могла загрузиться после прежнего сканирования.',flush=True)
                    args.reuse_cache=False
    if args.reuse_cache:
        cache = read_json(cache_file)
        if (cache['processId'], str(cache['processStartUtcTicks'])) != (target['pid'], target['ticks']):
            raise ValueError('Кэш относится к другой сессии игры')
    else:
        command([BINDING / 'FieldDump.exe', 'java/lang/Object', '--pid', target['pid'], '--refresh'], run, '01-scan', 360)
    cache = read_json(cache_file)
    if (cache['processId'], str(cache['processStartUtcTicks'])) != (target['pid'], target['ticks']):
        raise ValueError('Идентичность процесса изменилась при сканировании')
    shutil.copy2(cache_file, run / 'fielddump-classes.json')
    reused = False
    full_dump_performed = False
    if args.ensure:
        print('Проверяю сохранённые оффсеты; PID не определяет совместимость схемы.', flush=True)
        try:
            def refresh():
                command([BINDING / 'FieldDump.exe', 'java/lang/Object', '--pid', target['pid'], '--refresh'], run, '01-refresh-after-world', 360)
                current = read_json(cache_file)
                if (current['processId'], str(current['processStartUtcTicks'])) != (target['pid'], target['ticks']):
                    raise RuntimeError('Игра перезапущена при обновлении списка классов')
                shutil.copy2(cache_file, run / 'fielddump-classes.json')
                return current
            snapshot_path, cache = verify_or_refresh(cache, run, refresh) if args.reuse_cache else (try_previous_layout(cache, run), cache)
            reused = True
            print('Прежние оффсеты подтверждены. Полный дамп пропущен; обновляю адреса классов.', flush=True)
        except LayoutMismatch as error:
            print('Сохранённая схема не подходит: ' + str(error), flush=True)
    if not reused:
        # An unsupported profile cannot be fixed by repeatedly dumping the same loaded classes.
        saved = previous_capture(cache) if args.ensure else None
        if saved:
            snapshot_path = run / 'cached-offsets.json'
            shutil.copy2(saved, snapshot_path)
            print('Использую уже снятый дамп этой сессии и того же списка классов: ' + str(saved), flush=True)
        else:
            command([sys.executable, BINDING / 'dump_live_offsets.py', '--out', run / 'dump'], run, '02-fields')
            full_dump_performed = True
            snapshot_path = run / 'dump/offsets.json'
    snapshot = read_json(snapshot_path)
    classes = class_signatures(snapshot['classes'])
    (run / 'signatures.json').write_bytes(json_bytes(classes))
    icons = BINDING / 'icons.txt'
    previous_icons = icons.read_bytes() if icons.exists() else None
    fresh_icons = None
    try:
        session = bind(snapshot_path, run)
        fresh_icons = icons.read_bytes() if icons.exists() else None
    finally:
        if previous_icons is None:
            icons.unlink(missing_ok=True)
        else:
            icons.write_bytes(previous_icons)
    snapshot = read_json(snapshot_path)
    validate_session(session, snapshot)
    from jvm_layout import session_metadata
    session.update(session_metadata(read_json(BINDING/'fielddump-classes.json')))
    complete_bound_classes(session, snapshot, run)
    (run / 'enriched-offsets.json').write_bytes(json_bytes(snapshot))
    classes = class_signatures(snapshot['classes'])
    (run / 'signatures.json').write_bytes(json_bytes(classes))
    schema_id = hashlib.sha256(json_bytes(classes)).hexdigest()
    session['autoDumpSchema'] = schema_id
    session['autoDumpClasses'] = ';'.join(str(int(cl['klass'], 16)) + ',' + cl['name'] for cl in classes if cl['name'].startswith(('rustme/', 'ru/rustme/')))
    session['autoDumpReport'] = str(run / 'report.json')
    payload = json_bytes(session)
    (run / 'session.json').write_bytes(payload)
    changes = {
        PROJECT / 'src/client/game/generated/session.json': payload,
        BINDING / 'live-session.json': payload,
        PROJECT / 'bin/FreeCum/Release/session.json': payload,
    }
    if session.get('layoutVersion')=='auto-native-v1':
        from native_binding import make_profile
        changes[HERE/'profiles'/('native-'+schema_id[:16]+'.json')]=json_bytes(make_profile(session,snapshot))
    if not reused:
        changes[PROJECT / 'src/client/game/generated/autodump.generated.hpp'] = generate_header(classes, schema_id)
        changes[PROJECT / 'src/client/game/generated/classes.json'] = json_bytes(classes)
    for runtime in (PROJECT / 'bin').glob('*/Release'):
        if (runtime / 'weaver.dll').exists():
            changes[runtime / 'session.json'] = payload
    loot_reference=HERE/'reference'/'loot-layout.json'
    if loot_reference.exists():
        from module_loot import rebind
        loot_layout=rebind(read_json(loot_reference),cache,snapshot)
        if loot_layout is None:loot_layout={'processId':target['pid'],'processStartUtcTicks':target['ticks'],'supported':False}
        for path in list(changes):
            if path.name=='session.json' and 'bin' in path.relative_to(PROJECT).parts:
                changes[path.with_name('loot-layout.json')]=json_bytes(loot_layout)
    if fresh_icons:
        first = fresh_icons.decode('utf-8-sig').splitlines()[0].split()
        if first[:2] == ['WEAVER_ICONS', '2'] and first[2:] == [str(target['pid']), target['ticks']]:
            changes[icons] = fresh_icons
            for path in list(changes):
                if path.name == 'session.json' and 'bin' in path.relative_to(PROJECT).parts:
                    changes[path.with_name('icons.txt')] = fresh_icons
    memory = Memory(target['pid'])
    try:
        publish(changes, run / 'backup', lambda: memory.validate_start(target['ticks']))
    finally:
        memory.close()
    report = {'status': 'updated', 'processId': target['pid'], 'processStartUtcTicks': target['ticks'],
              'offsetsReused': reused, 'fullDumpPerformed': full_dump_performed,
              'layoutVersion': session.get('layoutVersion'), 'decodedClasses': len(classes),
              'fieldCount': sum(len(cl['fields']) for cl in classes), 'unresolvedClasses': snapshot['unresolvedClasses'],
              'schemaSha256': schema_id, 'changedFiles': [str(path.relative_to(PROJECT)) for path in changes],
              'runtimeReady': session.get('runtimeReady'), 'migrationStatus': session.get('migrationStatus'),
              'validatedFeatures': session.get('validatedFeatures', []), 'unvalidatedFeatures': session.get('unvalidatedFeatures', []),
              'moduleBindings': session.get('moduleBindings', {}),
              'rebuildRequired': not reused and session.get('layoutVersion') != 'auto-native-v1',
              'loadedClientReloaded': False, 'backup': str(run / 'backup')}
    (run / 'report.json').write_bytes(json_bytes(report))
    (HERE / 'latest-run.txt').write_text(str(run), encoding='utf-8')
    print('Обновлено классов: ' + str(len(classes)) + ', полей: ' + str(report['fieldCount']), flush=True)
    print('Исходники и session.json обновлены. Резервная копия: ' + str(run / 'backup'), flush=True)
    if session.get('runtimeReady') is False:
        print('Профиль проекта помечен runtimeReady=false: обновление оффсетов не завершает миграцию модулей.', flush=True)
    if report['rebuildRequired']:
        print('Для использования нового заголовка пересобери клиент; работающая DLL не перезагружалась.', flush=True)
    else:
        print('Клиент использует динамические привязки session.json; пересборка для этих оффсетов не требуется.', flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--pid', type=int)
    parser.add_argument('--reuse-cache', action='store_true')
    parser.add_argument('--ensure', action='store_true', help='Validate previous offsets before considering a full dump')
    args = parser.parse_args()
    run = HERE / 'runs' / datetime.now(timezone.utc).strftime('%Y%m%d-%H%M%S-%f')
    run.mkdir(parents=True)
    lock = open(HERE / 'autodump.lock', 'a+b')
    try:
        import msvcrt
        lock.seek(0)
        lock.write(b'0')
        lock.flush()
        lock.seek(0)
        msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
    except OSError:
        print('Другой автодампер уже работает.', flush=True)
        return 2
    try:
        run_dump(args, run)
        return 0
    except Exception as error:
        import traceback
        (run / 'error.txt').write_text(traceback.format_exc(), encoding='utf-8')
        (run / 'report.json').write_bytes(json_bytes({'status': 'failed', 'error': str(error)}))
        print('Ошибка: ' + str(error) + '\nОтчёт: ' + str(run), flush=True)
        return 1
    finally:
        lock.close()


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8', errors='replace')
    sys.stderr.reconfigure(encoding='utf-8', errors='replace')
    raise SystemExit(main())
