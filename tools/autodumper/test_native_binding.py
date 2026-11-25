import copy
import unittest
from native_binding import make_profile,relocate


class NativeBindingTests(unittest.TestCase):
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


if __name__=='__main__':unittest.main()
