import unittest
from unittest.mock import Mock,patch
from module_items import held_item,skin_materials,stack_roots,local_item
from native_discovery import build,gui_roles,complete_native_roles


class ModuleTests(unittest.TestCase):
    def test_native_renderer_signature_excludes_camera_state_with_extra_doubles(self):
        graph=Mock();graph.name.side_effect=lambda obj:{0x40000:'rustme/render',0x50000:'rustme/camera-state'}[obj]
        fields=[dict(name='f'+str(i),type='D',offset=16+i*8,access=0) for i in range(11)]
        graph.fields.side_effect=lambda name:fields[:6] if name=='rustme/render' else fields
        values=[10.3,100.,30.3,10.3,100.,30.3,0.,1.,2.,3.,4.]
        memory={base+f['offset']:v for base in (0x40000,0x50000) for f,v in zip(fields,values)}
        graph.number.side_effect=lambda address,fmt:memory[address]
        report={'roles':{'cameraKlass':{'status':'live-validated'},'minecraftKlass':{'object':'0x10000'},'worldBaseKlass':{'object':'0x30000'}},
                'localPlayerObject':'0x20000','decoders':{'bounds':{'fields':[dict(sampledValue=v) for v in (10.,100.,30.,10.6,101.8,30.6)]}}}
        with patch('boxed_profile.descendants',return_value=[(0x50000,[{'offset':12}]),(0x40000,[{'offset':16}])]):
            complete_native_roles(graph,report)
        self.assertEqual(report['roles']['renderManagerKlass']['resolvedClass'],'rustme/render')

    def test_local_weapon_uses_controller_route_instead_of_empty_shared_hand(self):
        graph=Mock();graph.classes={'rustme/stack':0x20000,'rustme/tag':0x30000}
        graph.name.side_effect=lambda obj:{0x10000:'rustme/mc',0x20000:'rustme/stack'}.get(obj,'rustme/tag')
        graph.references.side_effect=lambda obj:[({'offset':32},0x20000,'rustme/stack')] if obj==0x10000 else []
        graph.paths.return_value=[(0x40000,[{'offset':16}])]
        config={'itemStackKlass':'0x20000','autoHeldItemPath':'old-shared-player-route'}
        with patch('module_items.identifier',return_value=(0x30000,[{'offset':12}],'assault_rifle')),patch('module_items.path_string',return_value='32,131072'):
            result=local_item(graph,config,0x10000,0x50000,0x60000)
        self.assertEqual(result['status'],'bound')
        self.assertEqual(config['autoActiveItemIdentifier'],'assault_rifle')
        self.assertEqual(config['autoHeldItemPath'],'old-shared-player-route')
        self.assertEqual(config['autoLocalHeldItemPath'],'32,131072')

    def test_stack_search_excludes_shared_final_item_definition(self):
        graph=Mock();graph.classes={'rustme/stack':0x10000}
        graph.fields.return_value=[
            dict(type='Ljava/lang/Object;',offset=24,access=0),
            dict(type='Ljava/lang/Object;',offset=32,access=16),
            dict(type='Ljava/lang/Object;',offset=36,access=16|0x1000),
            dict(type='Ljava/lang/Object;',offset=112,access=8),
            dict(type='I',offset=12,access=0)]
        config={'itemStackKlass':'0x10000'};stack_roots(graph,config)
        self.assertEqual(config['autoItemMutableRoots'],'24')
        self.assertEqual(config['autoItemComponentRoots'],'36')

    def test_gui_roles_allow_added_synthetic_fields(self):
        leaf='ru/rustme/ui/element/screen/inventory/player/Inventory'
        def row(name,address,parent,fields):return dict(name=name,klass=hex(address),superKlass=hex(parent),fields=fields)
        old=[row('java/lang/Object',0x10000,0,[]),row('old/screen',0x10008,0x10000,[]),row('old/container',0x10010,0x10008,[]),row(leaf,0x10018,0x10010,[])]
        new=[row('java/lang/Object',0x20000,0,[]),row('new/screen',0x20008,0x20000,[{'synthetic':True}]),row('new/container',0x20010,0x20008,[]),row(leaf,0x20018,0x20010,[{'synthetic':True}])]
        report={'roles':{}}
        gui_roles({'classes':new},old,{'guiScreenKlass':'0x10008','guiContainerKlass':'0x10010'},report)
        self.assertEqual(report['roles']['guiScreenKlass']['resolvedClass'],'new/screen')
        self.assertEqual(report['roles']['guiContainerKlass']['resolvedClass'],'new/container')

    def test_missing_world_fails_before_gui_or_memory(self):
        with patch('native_discovery.gui_roles') as gui,patch('native_discovery.LiveGraph') as graph:
            with self.assertRaisesRegex(ValueError,'мир'):
                build({}, {}, {'roles':{}}, [], {})
            gui.assert_not_called();graph.assert_not_called()

    def test_empty_hand_does_not_publish_invented_item_paths(self):
        graph=Mock();graph.references.return_value=[];config={}
        result=held_item(graph,config,100)
        self.assertEqual(result['status'],'unavailable');self.assertEqual(config,{})

    def test_ambiguous_active_items_are_rejected(self):
        graph=Mock();graph.references.return_value=[({'offset':20,'access':0},200,'rustme/stack'),({'offset':24,'access':0},300,'rustme/stack')]
        graph.fields.return_value=[{'type':'I','access':0}];graph.paths.return_value=[(400,[{'offset':12}])]
        config={}
        with patch('module_items.identifier',return_value=(500,[{'offset':16}],'assault_rifle')):
            self.assertEqual(held_item(graph,config,100)['status'],'unavailable')
        self.assertEqual(config,{})

    def test_skin_discovery_requires_equipped_item(self):
        graph=Mock();config={}
        self.assertEqual(skin_materials(graph,config)['status'],'unavailable')
        graph.references.assert_not_called()


if __name__=='__main__':unittest.main()
