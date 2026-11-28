import unittest
from jvm_layout import session_metadata


class JvmLayoutTests(unittest.TestCase):
    def test_jvm_layout_is_independent_of_game_coordinate_representation(self):
        old=session_metadata({'poolOffset':0x168,'nameIndexOffset':0x19a})
        new=session_metadata({'poolOffset':0x128,'nameIndexOffset':0x1c8})
        self.assertEqual(old['jvmMirrorOffset'],0x70)
        self.assertEqual(new['jvmMirrorOffset'],0xf8)
        self.assertEqual(new['jvmSuperOffset'],0xa0)

    def test_unknown_jvm_is_rejected_instead_of_using_a_game_version_guess(self):
        with self.assertRaisesRegex(ValueError,'Unsupported JVM'):session_metadata({'poolOffset':0x999})


if __name__=='__main__':unittest.main()
