"""R51 binds a rebuilt preparer and the R50 loader to one payload, without a camera."""
import hashlib
import json
import re
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
COMMON = ROOT / 'native/installer/common'
PAYLOAD = '68f2202b73df0e1af5897e7d93c3efea6127fc3e2d9c2baa6f40954387dcad15'
R49_PREPARER = '93fb34eb2d8a065269628d05e5f1d05c41cf28b80a1d3859692c2f3798ba9467'
R49_PAYLOAD = 'ac1220920e9a78df523f81a8a9e34deae4b9addc59ac1b221306e7c5be0f4316'


def pin_of(path):
    text = path.read_text()
    match = re.fullmatch(r'#define QTU_PAYLOAD_SHA_BYTES \{(.+)\}\n', text)
    if not match:
        raise AssertionError('unexpected release pin format in ' + str(path))
    return bytes(int(v, 16) for v in match.group(1).split(','))


class R51FullKit(unittest.TestCase):
    def test_preparer_and_loader_are_pinned_to_the_same_payload(self):
        # The R47 RC1 defect class: preparer and loader pinned a different image
        # than the one shipped, so a factory install refused the kit.
        self.assertEqual(pin_of(COMMON / 'release.generated.h').hex(), PAYLOAD)
        self.assertEqual(pin_of(ROOT / 'native/installer/release.generated.h').hex(), PAYLOAD)
        self.assertNotEqual(pin_of(COMMON / 'release.generated.h').hex(), R49_PAYLOAD)

    def test_records_agree_on_the_shipped_payload_and_preparer(self):
        rebuild = json.loads((COMMON / 'REBUILD-VERIFICATION.json').read_text())
        extract = json.loads((COMMON / 'DIRECT-EXTRACT-VALIDATION.json').read_text())
        proof = json.loads((ROOT / 'native/R51-validation.json').read_text())
        self.assertTrue(rebuild['passed'] and extract['passed'] and rebuild['camera_accessed'] is False)
        for record in (rebuild, extract, proof):
            self.assertEqual(record['native_payload_sha256'] if 'native_payload_sha256' in record
                             else record['native_image_sha256'], PAYLOAD)
        self.assertEqual(rebuild['preparer_sha256'], extract['shipped_preparer_sha256'])
        self.assertEqual(proof['preparer_sha256'], rebuild['preparer_sha256'])
        self.assertEqual(proof['native_payload_sha256'], PAYLOAD)

    def test_toolchain_equivalence_gate_reproduces_the_shipped_R49_binaries(self):
        # Trusting a rebuild for a new payload requires proving the same builder
        # recreates the previous release byte-for-byte first.
        gate = json.loads((COMMON / 'REBUILD-VERIFICATION.json').read_text()
                          )['previous_release_rebuild_gate']
        self.assertTrue(gate['matches_shipped_R49_preparer'])
        self.assertEqual(gate['reproduced_preparer_sha256'], R49_PREPARER)
        self.assertEqual(gate['payload_rebuilt'], R49_PAYLOAD)
        self.assertTrue(gate['matches_shipped_R49_ENV_template'])

    def test_builder_would_regenerate_exactly_the_committed_pin(self):
        # build_preparer.py writes the pin from the payload digest; the committed
        # header must be what that code produces, not a hand-edited value.
        generated = ('#define QTU_PAYLOAD_SHA_BYTES {' +
                     ','.join('0x' + PAYLOAD[n:n + 2] for n in range(0, 64, 2)) + '}\n')
        self.assertEqual((COMMON / 'release.generated.h').read_text(), generated)

    def test_common_manifest_and_release_fields_match_the_kit(self):
        manifest = json.loads((COMMON / 'SOURCE-MANIFEST.json').read_text())
        self.assertEqual(manifest['release'], 'QC5-R51-SD')
        self.assertEqual(manifest['native_image_sha256'], PAYLOAD)
        self.assertEqual(manifest['common_native_image_release'], 'r51-sd')
        for name, wanted in manifest['files'].items():
            with self.subTest(name=name):
                body = (COMMON / name).read_bytes()
                self.assertEqual(hashlib.sha256(body).hexdigest(), wanted)

    def test_shipped_instructions_identify_R51_and_not_R49(self):
        for name in ['LEGGIMI.txt', 'AVVIO-RAPIDO.txt']:
            text = (COMMON / name).read_text()
            self.assertIn('R51', text)
            self.assertNotIn('QC5 R49 STABILE', text)
        self.assertIn('R51', (COMMON / 'RIPRISTINO.txt').read_text())

    def test_validation_keeps_the_physical_boundary_explicit(self):
        proof = json.loads((ROOT / 'native/R51-validation.json').read_text())
        self.assertTrue(proof['payload_origin']['identical_to_R50_target'])
        self.assertTrue(proof['payload_origin']['reconstruction_uses_only_published_assets'])
        self.assertFalse(proof['hardware']['new_physical_test_in_this_release'])
        self.assertFalse(proof['hardware']['cold_factory_install_of_this_payload_physically_repeated'])
        self.assertFalse(proof['offline']['camera_accessed'])
        self.assertFalse(proof['offline']['flash_written'])
        self.assertTrue(any('cold factory' in line.lower() for line in proof['limits']))


if __name__ == '__main__':
    unittest.main()
