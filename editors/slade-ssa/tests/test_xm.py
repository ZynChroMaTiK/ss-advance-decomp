import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'backend'))
import xm_profile


def module():
    header = bytearray(336)
    header[:17] = b'Extended Module: '
    header[37] = 26
    struct.pack_into('<HI8H', header, 58, 0x104, 276, 1, 0, 2, 1, 1, 1, 6, 125)
    pattern = struct.pack('<IBHH', 9, 0, 1, 6) + bytes([48, 1, 0x40, 0, 0, 0x80])
    instrument = bytearray(263)
    struct.pack_into('<I', instrument, 0, 263)
    struct.pack_into('<HI', instrument, 27, 1, 40)
    sample = bytearray(40)
    struct.pack_into('<III', sample, 0, 4, 0, 4)
    sample[12], sample[14], sample[15] = 64, 1, 128
    return header + pattern + instrument + sample + bytes([0, 32, 0, 224])


class XMTests(unittest.TestCase):
    def test_embedded_mono_and_packed_pattern(self):
        self.assertEqual(xm_profile.validate(module()), {'channels': 2, 'patterns': 1, 'instruments': 1, 'samples': 1})
        data = module()
        data[336 + 15 + 263 + 14] = 17
        xm_profile.validate(data)

    def test_every_truncation_is_rejected(self):
        data = module()
        for length in range(len(data)):
            with self.subTest(length=length), self.assertRaises(ValueError):
                xm_profile.validate(data[:length])

    def test_profile_extensions_and_bad_references(self):
        for offset, value in ((68, 33), (80, 1), (336+9, 98), (336+10, 2),
                              (336+12, 0x23), (336+15+33, 1),
                              (336+15+263+14, 33), (336+15+263+17, 0xad),
                              (336+15+263+8, 5)):
            data = module()
            data[offset] = value
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                xm_profile.validate(data)
        with self.assertRaises(ValueError): xm_profile.validate(module() + b'extension')


if __name__ == '__main__': unittest.main()
