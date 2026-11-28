import importlib.util
from pathlib import Path
import tempfile
import unittest
from unittest import mock
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / 'binding'))
import schema_index

spec = importlib.util.spec_from_file_location('autodump', Path(__file__).with_name('auto_dump.py'))
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


class AutoDumpTests(unittest.TestCase):
    def test_missing_class_refreshes_cache_before_rejecting_layout(self):
        stale={'names':[]}; fresh={'names':['rustme/root']}; target=Path('confirmed.json')
        with mock.patch.object(module,'PROJECT',Path('__missing_project_fixture__')),mock.patch.object(module,'BINDING',Path('__missing_binding_fixture__')),mock.patch.object(module,'try_previous_layout',side_effect=[module.MissingRole('root'),target]) as verify:
            refresh=mock.Mock(return_value=fresh)
            path,cache=module.verify_or_refresh(stale,Path('.'),refresh)
            self.assertEqual(path,target);self.assertIs(cache,fresh)
            refresh.assert_called_once();self.assertEqual(verify.call_count,2)

    def test_fresh_scan_is_not_repeated_when_old_classes_are_gone(self):
        with tempfile.TemporaryDirectory() as temporary:
            (Path(temporary)/'fielddump-classes.json').write_text('{}')
            with mock.patch.object(module,'BINDING',Path(temporary)),mock.patch.object(module,'try_previous_layout',side_effect=module.MissingRole('renamed')):
                refresh=mock.Mock()
                with self.assertRaises(module.MissingRole):module.verify_or_refresh({},Path(temporary),refresh)
                refresh.assert_not_called()

    def test_changed_offsets_do_not_refresh_class_cache(self):
        with mock.patch.object(module,'try_previous_layout',side_effect=module.LayoutMismatch('offset changed')):
            refresh=mock.Mock()
            with self.assertRaises(module.LayoutMismatch):module.verify_or_refresh({},Path('.'),refresh)
            refresh.assert_not_called()

    def previous_fixture(self, directory):
        project=Path(directory)
        generated=project/'src/client/game/generated'
        generated.mkdir(parents=True)
        runtime=project/'bin/FreeCum/Release'
        runtime.mkdir(parents=True)
        fields=[{'name':'x','type':'I','offset':12,'access':0}]
        previous=[{'name':'rustme/root','klass':'0x10000','superKlass':'0x0','fields':fields}]
        (generated/'classes.json').write_bytes(module.json_bytes(previous))
        roles={key:'0x10000' for key in ('minecraftKlass','entityBaseKlass','boundsKlass','renderManagerKlass','layoutRootKlass','layoutRootOwnerKlass')}
        (runtime/'session.json').write_bytes(module.json_bytes(roles))
        return {'processId':123,'processStartUtcTicks':'5','names':['rustme/root'],'addresses':['0x20000']},fields

    def test_restart_reuses_confirmed_offsets_and_relocates_classes(self):
        with tempfile.TemporaryDirectory() as temporary:
            cache,fields=self.previous_fixture(temporary)
            memory=mock.Mock(super_offset=80)
            memory.q.return_value=0
            with mock.patch.object(module,'PROJECT',Path(temporary)),mock.patch.object(schema_index,'Memory',return_value=memory),mock.patch.object(schema_index,'schema',return_value={'fields':fields}):
                path=module.try_previous_layout(cache,Path(temporary))
                data=module.read_json(path)
                self.assertEqual(data['classes'][0]['klass'],'0x20000')
                self.assertEqual(data['classes'][0]['fields'][0]['offset'],12)
                self.assertEqual(data['processId'],123)
            memory.close.assert_called_once()

    def test_changed_offsets_are_a_layout_mismatch(self):
        with tempfile.TemporaryDirectory() as temporary:
            cache,fields=self.previous_fixture(temporary)
            changed=[dict(fields[0],offset=16)]
            memory=mock.Mock(super_offset=80)
            with mock.patch.object(module,'PROJECT',Path(temporary)),mock.patch.object(schema_index,'Memory',return_value=memory),mock.patch.object(schema_index,'schema',return_value={'fields':changed}):
                with self.assertRaises(module.LayoutMismatch):module.try_previous_layout(cache,Path(temporary))
            memory.close.assert_called_once()

    def test_access_error_does_not_authorize_full_dump(self):
        with tempfile.TemporaryDirectory() as temporary:
            cache,_=self.previous_fixture(temporary)
            with mock.patch.object(module,'PROJECT',Path(temporary)),mock.patch.object(schema_index,'Memory',side_effect=OSError('access denied')):
                with self.assertRaises(OSError):module.try_previous_layout(cache,Path(temporary))

    def test_publication_rolls_back_after_identity_changes(self):
        with tempfile.TemporaryDirectory() as temporary:
            old_project = module.PROJECT
            module.PROJECT = Path(temporary)
            try:
                original = Path(temporary) / 'existing.json'
                new = Path(temporary) / 'generated.hpp'
                original.write_bytes(b'original')
                calls = []

                def validate():
                    calls.append(True)
                    if len(calls) == 2:
                        raise ValueError('process restarted')

                backup = Path(temporary) / 'backup'
                with self.assertRaisesRegex(ValueError, 'process restarted'):
                    module.publish({original: b'new', new: b'new'}, backup, validate)
                self.assertEqual(original.read_bytes(), b'original')
                self.assertFalse(new.exists())
                self.assertEqual((backup / 'existing.json').read_bytes(), b'original')
            finally:
                module.PROJECT = old_project

    def test_refuses_files_outside_project(self):
        with tempfile.TemporaryDirectory() as temporary:
            with self.assertRaises(ValueError):
                module.publish({Path(temporary) / 'outside': b'bad'}, Path(temporary) / 'backup', lambda: None)
            self.assertFalse((Path(temporary) / 'outside').exists())

    def test_signatures_identify_ambiguous_shapes(self):
        classes = [{'name': name, 'klass': hex(index), 'superKlass': '0x0',
                    'fields': [{'name': field, 'type': 'Lrustme/' + target + ';', 'offset': 12, 'access': 0}]}
                   for index, (name, field, target) in enumerate([('rustme/1', 'a', '3'), ('rustme/2', 'b', '4')], 100)]
        signatures = module.class_signatures(classes)
        self.assertEqual(signatures[0]['shapeSha256'], signatures[1]['shapeSha256'])
        self.assertNotEqual(signatures[0]['layoutSha256'], signatures[1]['layoutSha256'])
        self.assertTrue(all(not row['shapeUnique'] for row in signatures))

    def test_rejects_session_from_previous_process_instance(self):
        with self.assertRaisesRegex(ValueError, 'другой сессии'):
            module.validate_session({'processId': 10, 'processStartUtcTicks': '1'}, {'processId': 10, 'processStartUtcTicks': '2'})

    def test_rejects_unscanned_class_in_live_fields(self):
        session = {'processId': 10, 'processStartUtcTicks': '1', 'liveFields': '999,12,x', 'liveRefs': '100,12'}
        for key in ('minecraftKlass', 'entityBaseKlass', 'boundsKlass', 'renderManagerKlass', 'layoutRootKlass', 'layoutRootOwnerKlass'):
            session[key] = '0x64'
        snapshot = {'processId': 10, 'processStartUtcTicks': '1', 'classes': [{'klass': '0x64'}]}
        with self.assertRaisesRegex(ValueError, 'Недопустимое поле'):
            module.validate_session(session, snapshot)


if __name__ == '__main__':
    unittest.main()
