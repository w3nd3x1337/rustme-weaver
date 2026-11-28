import unittest
from types import SimpleNamespace
from signature_index import schema_match,definitions,resolve


class SignatureTests(unittest.TestCase):
    def test_hit_packet_binds_when_enum_has_not_initialized(self):
        packet='ru/rustme/network/damage/HitMarkerPacketData'
        fields=[dict(name='kind',type='Lru/rustme/network/damage/HitMarkerKind;',offset=44,access=0)]
        graph=SimpleNamespace(classes={packet:0x10000},fields=lambda name:fields)
        result=resolve(graph,'hit-feedback',with_owners=False)
        self.assertEqual(result['status'],'matched')
        self.assertEqual(result['anchor'],packet)
        self.assertEqual(result['fields'],{'kind':44})
        graph.semantic_signature_cache={};fields[0]['type']='I'
        self.assertEqual(resolve(graph,'hit-feedback',with_owners=False)['status'],'unavailable')

    def test_recoil_keyframes_follow_relocated_float_fields(self):
        spec=definitions()['recoil-frame'];fields=[dict(name=name,type='F',offset=offset,access=0) for name,offset in [('time',40),('min',48),('max',24)]]
        graph=SimpleNamespace(classes={spec['anchor']:0x123000},fields=lambda name:fields)
        self.assertEqual(schema_match(graph,spec)['fields'],{'time':40,'min':48,'max':24})
        fields[1]['type']='Ljava/lang/Float;'
        self.assertEqual(schema_match(graph,spec)['status'],'unavailable')

    def graph(self,offset=12,typ='F'):
        return SimpleNamespace(classes={'stable/Packet':0x10000},fields=lambda name:[dict(name='speed',type=typ,offset=offset,access=0)])

    def test_stable_signature_returns_new_offsets_after_relocation(self):
        spec=dict(anchor='stable/Packet',fields={'speed':'F'})
        self.assertEqual(schema_match(self.graph(),spec)['fields']['speed'],12)
        self.assertEqual(schema_match(self.graph(48),spec)['fields']['speed'],48)

    def test_changed_field_representation_does_not_match(self):
        self.assertEqual(schema_match(self.graph(typ='I'),dict(anchor='stable/Packet',fields={'speed':'F'}))['status'],'unavailable')


if __name__=='__main__':unittest.main()
