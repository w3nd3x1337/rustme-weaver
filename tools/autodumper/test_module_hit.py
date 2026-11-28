import unittest
from unittest.mock import Mock, patch
from module_hit import bind


class HitBindingTests(unittest.TestCase):
    def graph(self, duplicate=False):
        graph=Mock()
        graph.classes={'ru/rustme/network/damage/HitMarkerKind':0x30000,'rustme/marker':0x20000}
        graph.name.side_effect=lambda obj:'rustme/marker' if obj in (0x20000,0x21000) else 'rustme/mc'
        roots=[({'offset':24},0x20000,'rustme/marker')]
        if duplicate:roots.append(({'offset':28},0x21000,'rustme/marker'))
        graph.references.side_effect=lambda obj:roots if obj==0x10000 else []
        graph.fields.return_value=[dict(type='J',offset=16,access=0),dict(type='J',offset=24,access=0)]
        graph.number.return_value=0
        return graph

    def test_unique_uninitialized_native_hit_clocks_bind_before_first_hit(self):
        config={}
        with patch('module_hit.numeric_fields',return_value=[]),patch('signature_index.resolve',return_value={'owners':['rustme/marker']}),patch('module_hit.path_string',return_value='24,131072'):
            result=bind(self.graph(),config,0x10000,0x40000,0x50000)
        self.assertEqual(result['status'],'bound')
        self.assertEqual(config['autoHitDecoders'],'')
        self.assertEqual(config['autoHitClockUnordered'],1)

    def test_multiple_uninitialized_listeners_are_not_guessed(self):
        config={}
        with patch('module_hit.numeric_fields',return_value=[]),patch('signature_index.resolve',return_value={'owners':['rustme/marker']}):
            result=bind(self.graph(True),config,0x10000,0x40000,0x50000)
        self.assertEqual(result['status'],'unavailable')
        self.assertEqual(config,{})


if __name__=='__main__':unittest.main()
