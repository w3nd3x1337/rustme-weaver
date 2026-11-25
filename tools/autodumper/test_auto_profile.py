import unittest
from auto_profile import LiveGraph, confident_candidate, rank_roles, scalar_codec, shape


def entry(name, address, fields):
    return {'name': name, 'klass': hex(address), 'superKlass': '0x0', 'fields': fields}


class AutoProfileTests(unittest.TestCase):
    def test_stale_process_snapshot_rejected_before_reading_memory(self):
        with self.assertRaisesRegex(ValueError,'different process instances'):
            LiveGraph({'processId':1,'processStartUtcTicks':'1'}, {'processId':1,'processStartUtcTicks':'2'})

    def test_class_address_change_rejected_before_reading_memory(self):
        with self.assertRaisesRegex(ValueError,'Class address changed'):
            LiveGraph({'processId':1,'processStartUtcTicks':'1','classes':[entry('root',100,[])]},
                      {'processId':1,'processStartUtcTicks':'1','names':['root'],'addresses':['0x200']})
    def test_offsets_and_obfuscated_names_do_not_define_identity(self):
        old=entry('rustme/1',100,[{'name':'old','type':'D','offset':16,'access':17}])
        new=entry('rustme/2',200,[{'name':'new','type':'D','offset':48,'access':17}])
        self.assertEqual(shape(old),shape(new))
        report=rank_roles([old],[new],{'boundsKlass':'0x64'})
        self.assertEqual(confident_candidate(report['boundsKlass']),'rustme/2')
        self.assertEqual(report['boundsKlass']['status'],'unverified')
        self.assertNotIn('resolvedClass',report['boundsKlass'])

    def test_identical_structures_remain_ambiguous(self):
        fields=[{'name':'x','type':'D','offset':16,'access':17}]
        old=entry('rustme/1',100,fields)
        report=rank_roles([old],[entry('rustme/2',200,fields),entry('rustme/3',300,fields)],{'boundsKlass':'0x64'})
        self.assertIsNone(confident_candidate(report['boundsKlass']))

    def test_native_storage_does_not_prove_coordinate_semantics(self):
        codec=scalar_codec({'type':'D'})
        self.assertEqual(codec['format'],'<d')
        self.assertEqual(codec['semanticDecoder'],'unverified')

    def test_reference_is_not_assumed_to_be_encoded_number(self):
        codec=scalar_codec({'type':'Ljava/lang/Object;'})
        self.assertEqual(codec['storage'],'reference')
        self.assertNotIn('rotation',codec)

    def test_boxed_storage_keeps_semantics_unverified(self):
        codec=scalar_codec({'type':'Ljava/lang/Integer;'})
        self.assertEqual(codec['valueOffset'],12)
        self.assertEqual(codec['semanticDecoder'],'unverified')

    def test_type_and_access_changes_affect_identity(self):
        a=entry('x',1,[{'name':'x','type':'D','offset':16,'access':17}])
        b=entry('y',2,[{'name':'x','type':'J','offset':16,'access':17}])
        self.assertNotEqual(shape(a),shape(b))


if __name__ == '__main__':
    unittest.main()
