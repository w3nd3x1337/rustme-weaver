import struct
import unittest
from boxed_decoder import bounds


class BoxedDecoderTests(unittest.TestCase):
    def fixture(self):
        width=struct.unpack('<f',struct.pack('<f',.6))[0]
        height=struct.unpack('<f',struct.pack('<f',1.8))[0]
        values=[-2802.,137.,1768.-width,-2802.+width,137.+height,1768.]
        codecs=[(16,40,19,32),(32,44,57,32),(28,36,6,32),(20,0,33,64),(12,0,35,64),(24,48,13,32)]
        rows={}
        for value,(low,high,rotation,size) in zip(values,codecs):
            raw=struct.unpack('<Q',struct.pack('<d',value))[0]
            raw=((raw<<rotation)|(raw>>(64-rotation)))&((1<<64)-1)
            rows[low]=dict(field={'offset':low},type='java/lang/Long' if size==64 else 'java/lang/Integer',value=raw if size==64 else raw&0xffffffff)
            if high:rows[high]=dict(field={'offset':high},type='java/lang/Integer',value=raw>>32)
        return list(rows.values()),values

    def test_unique_partition_decodes_all_coordinates_without_reusing_fields(self):
        numbers,expected=self.fixture();found=bounds(numbers)
        self.assertEqual(len(found),1)
        for actual,wanted in zip(found[0],expected):self.assertAlmostEqual(actual[0],wanted,places=9)
        combined=0
        for _,mask,_ in found[0]:self.assertFalse(combined&mask);combined|=mask
        self.assertEqual(combined,(1<<len(numbers))-1)

    def test_incomplete_coordinate_storage_is_rejected(self):
        numbers,_=self.fixture()
        self.assertEqual(bounds(numbers[:-1]),[])

    def test_zeroed_object_is_not_mistaken_for_player_bounds(self):
        numbers,_=self.fixture()
        for number in numbers:number['value']=0
        self.assertEqual(bounds(numbers),[])


if __name__=='__main__':unittest.main()
