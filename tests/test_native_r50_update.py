"""Offline R50 update tests. No camera, genuine image or SD card required."""
import hashlib
from pathlib import Path
import runpy
import tempfile
import unittest

TOOLS = Path(__file__).resolve().parents[1] / 'native' / 'installer' / 'updates'
reconstruct = runpy.run_path(str(TOOLS / 'aggiorna_qc5.py'))['reconstruct']
support = runpy.run_path(str(TOOLS / 'sd_support.py'))


class NativeR50Update(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.base = bytes(range(256)) * (0x750000 // 256)
        cls.digest = hashlib.sha256(cls.base).hexdigest()

    def patch(self, blocks, data=b'XY', digest=None):
        return reconstruct(self.base, data, {'base_sha256': digest or self.digest,
                                            'blocks': blocks})

    def test_literal_and_original_ranges(self):
        blocks = [[0, 3], [-1, 1], [20, 7], [-1, 1], [12, len(self.base)-12]]
        expected = self.base[:3] + b'X' + self.base[20:27] + b'Y' + self.base[12:]
        self.assertEqual(self.patch(blocks), expected)

    def test_rejects_different_source(self):
        with self.assertRaises(ValueError):
            self.patch([[0, len(self.base)]], b'', '0' * 64)

    def test_rejects_bad_ranges_and_incomplete_updates(self):
        size = len(self.base)
        for blocks in ([[-1, 3]], [[0, size]], [[-2, 1]], [[size, 1]],
                       [[0, 0]], [[0, -1]], [[0, size], [-1, 2]],
                       [[0, size-3], [-1, 2]], [[True, 1]]):
            with self.subTest(blocks=blocks), self.assertRaises(ValueError):
                self.patch(blocks)

    def test_pending_copy_and_original_are_left_alone(self):
        with tempfile.TemporaryDirectory() as d:
            card = Path(d)
            pending, original = card / 'Q73LOG.BIN.NEW', card / 'Q73LOG.BIN'
            pending.write_bytes(b'pending')
            original.write_bytes(b'original')
            with self.assertRaises(ValueError):
                support['write'](card, original.name, b'replacement')
            self.assertEqual(original.read_bytes(), b'original')
            self.assertEqual(pending.read_bytes(), b'pending')

    def test_only_unit_directory_on_selected_card_is_accepted(self):
        with tempfile.TemporaryDirectory() as d:
            for name in ('../other', 'qc5-backups/unit-Ab0011/../', '/unit-Ab0011'):
                with self.subTest(name=name), self.assertRaises(ValueError):
                    support['unit_pair'](Path(d), name)
