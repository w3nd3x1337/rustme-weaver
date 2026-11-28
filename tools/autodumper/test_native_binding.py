import copy
import unittest
from unittest import mock
from native_binding import make_profile,relocate


class NativeBindingTests(unittest.TestCase):
    def setUp(self):
        patcher=mock.patch('native_binding.refresh_modules',return_value={})
        patcher.start();self.addCleanup(patcher.stop)

    def fixture(self):
        fields=[dict(name='f'+str(n),type='D',offset=n,access=0) for n in (16,24,32,40,48,56)]
        fields += [dict(name='root',type='Ljava/lang/Object;',offset=112,access=8),dict(name='camera',type='Ljava/lang/Object;',offset=16,access=8)]
        snapshot=dict(classes=[dict(name='rustme/root',klass='0x10000',superKlass='0x0',fields=fields)])
        session={key:'0x10000' for key in ('minecraftKlass','entityBaseKlass','boundsKlass','renderManagerKlass','layoutRootKlass','layoutRootOwnerKlass','worldBaseKlass','cameraKlass','timerKlass')}
        session.update(autoLocalPath='16,65536',autoBoundsPath='16,65536',layoutRootStaticOffset=112,
                       autoPlayersField=24,autoScreenOffset=32,autoTimerField=40,
                       autoBoundsOffsets='16,24,32,40,48,56',autoOriginOffsets='16,24,32,40,48,56',autoCameraSlots='16',
                       autoHitMarkerObject='0xdeadbeef')
        profile=make_profile(session,snapshot)
        profile['classes']={str(k):v for k,v in profile['classes'].items()}
        current=copy.deepcopy(snapshot);current['classes'][0]['klass']='0x20000'
        cache=dict(names=['rustme/root'],addresses=['0x20000'],processId=8,processStartUtcTicks='9')
        return profile,current,cache

    def test_restart_relocates_class_paths_and_discards_heap_addresses(self):
        p,s,c=self.fixture();v=relocate(p,s,c)
        self.assertEqual(v['autoLocalPath'],'16,131072')
        self.assertEqual(v['minecraftKlass'],'0x20000')
        self.assertEqual(v['autoHitMarkerObject'],'0x0')
        self.assertEqual(v['processId'],8)

    def test_changed_offset_uses_field_identity_and_distinguishes_static(self):
        p,s,c=self.fixture();s['classes'][0]['fields'][0]['offset']=20
        v=relocate(p,s,c)
        self.assertEqual(v['autoBoundsOffsets'],'20,24,32,40,48,56')
        self.assertEqual(v['autoCameraSlots'],'16')

    def test_changed_storage_rejects_old_numeric_decoder(self):
        p,s,c=self.fixture();s['classes'][0]['fields'][0]['type']='J'
        with self.assertRaisesRegex(ValueError,'no longer matches'):relocate(p,s,c)

    def test_missing_class_does_not_reuse_old_address(self):
        p,s,c=self.fixture();c['names']=[];c['addresses']=[]
        with self.assertRaises(ValueError):relocate(p,s,c)

    def test_static_key_map_offset_and_skin_fields_are_relocated(self):
        p,s,c=self.fixture();p['session'].update(keyBindingKlass='0x10000',autoKeyMapField=112,
            skinLoaderKlass='0x10000',skinModelKlass='0x10000',autoSkinCacheField=112,autoSkinNameField=24,autoSkinTexturesField=32)
        next(f for f in s['classes'][0]['fields'] if f['name']=='root')['offset']=120
        v=relocate(p,s,c)
        self.assertEqual(v['autoKeyMapField'],120)
        self.assertEqual(v['autoSkinCacheField'],120)
        self.assertEqual(v['skinModelKlass'],'0x20000')

    def test_hit_marker_root_path_survives_restart(self):
        p,s,c=self.fixture();p['session'].update(hitMarkerKlass='0x10000',autoHitMarkerPath='24,65536',autoHitBeginField=32,autoHitEndField=40)
        v=relocate(p,s,c)
        self.assertEqual(v['autoHitMarkerPath'],'24,131072')
        self.assertEqual(v['autoHitMarkerObject'],'0x0')

    def test_boxed_coordinate_decoders_relocate_both_halves(self):
        p,s,c=self.fixture();p['session']['autoBoundsDecoders']=';'.join(['16,24,19,32']*6)
        next(f for f in s['classes'][0]['fields'] if f['name']=='f16')['offset']=20
        next(f for f in s['classes'][0]['fields'] if f['name']=='f24')['offset']=28
        self.assertEqual(relocate(p,s,c)['autoBoundsDecoders'],';'.join(['20,28,19,32']*6))

    def test_item_component_fields_relocate_after_offset_change(self):
        p,s,c=self.fixture();p['session'].update(itemStackKlass='0x10000',autoItemMutableRoots='16,24',autoItemComponentRoots='32')
        next(f for f in s['classes'][0]['fields'] if f['name']=='f24')['offset']=28
        v=relocate(p,s,c)
        self.assertEqual(v['autoItemMutableRoots'],'16,28')
        self.assertEqual(v['autoItemComponentRoots'],'32')


if __name__=='__main__':unittest.main()
