import struct
import unittest
from module_icons import reference_pairs


class IconAxisTests(unittest.TestCase):
    def test_axes_are_proven_by_item_regions_instead_of_field_order(self):
        values=[.125,.15625,.5,.53125]
        nums=[dict(field={'offset':off},value=struct.unpack('<I',struct.pack('<f',value))[0]) for off,value in zip((12,16,20,24),values)]
        rows=[('item_'+str(i),'new/sprite',nums) for i in range(16)]
        reference={name:[.125,.5,.15625,.53125] for name,_,_ in rows}
        rotations={off:(0,[]) for off in (12,16,20,24)}
        self.assertEqual(reference_pairs(rows,rotations,[(20,24),(12,16)],reference),[(12,16),(20,24)])
        self.assertIsNone(reference_pairs(rows[:3],rotations,[(12,16),(20,24)],reference))
        reference['item_1']=[0,0,1,1]
        self.assertIsNone(reference_pairs(rows,rotations,[(12,16),(20,24)],reference))


if __name__=='__main__':unittest.main()
