import copy
import unittest
from module_loot import rebind

class LootBindingsTest(unittest.TestCase):
    def setUp(self):
        self.reference={'roles':{'screenKlass':'screen'},'layout':{'screenNodes':12},'checks':{'screenNodes':{'role':'screenKlass','name':'nodes','type':'Ljava/util/ArrayList;'}}}
        self.cache={'names':['screen'],'addresses':['0x90000'],'processId':77,'processStartUtcTicks':'12345'}
        self.snapshot={'classes':[{'name':'screen','klass':'0x90000','superKlass':'0x0','fields':[{'name':'nodes','type':'Ljava/util/ArrayList;','offset':64,'access':1}]}]}
    def test_refreshes_addresses_process_identity_and_field_offsets(self):
        layout=rebind(self.reference,self.cache,self.snapshot)
        self.assertEqual((layout['screenKlass'],layout['screenNodes'],layout['processId'],layout['processStartUtcTicks']),('0x90000',64,77,'12345'))
    def test_unknown_role_or_changed_descriptor_rejects_layout(self):
        cache=copy.deepcopy(self.cache);cache['names']=['unrelated']
        self.assertIsNone(rebind(self.reference,cache,self.snapshot))
        self.snapshot['classes'][0]['fields'][0]['type']='I'
        self.assertIsNone(rebind(self.reference,self.cache,self.snapshot))
    def test_static_field_cannot_replace_an_instance_field(self):
        self.snapshot['classes'][0]['fields'][0]['access']=9
        self.assertIsNone(rebind(self.reference,self.cache,self.snapshot))

if __name__=='__main__':unittest.main()
