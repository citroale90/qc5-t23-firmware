"""R54 is asserted from its own record: the repository does not carry its source.

R54 was produced outside this repository and its patch only partly maps onto the
public tree, so the record - not the working tree - is what can be checked here.
"""
import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
RELEASE = 'QC5-7.3.1-R54'
PAYLOAD = 'baebefec6aead323ab7de5ff137c74da4c802d64ba5716098652f523d8bbe0ba'
BASE = 'ea041c5d6a84f4325a152b753f3eb6387ed5345141ba4e802401de22113335df'
LOADER = '7fc9f649d474b2d1981e40b7f232d873c9f1b5ee8ca0ed94396c1f5fdb5c8adb'
DELTA = '33150025529712c86ff150ed052758c86d70b00611de300b3f76f1c7c1c70a4f'
DELTA_BYTES = 1330688
RUNTIME_MD5 = '3604de322382b571482fafc949d680a6'
PATCH = 'native/patches/Web-R54.patch'
PATCH_SHA = 'c784a803e1acd1e10601465ddb34efe5607c02937c014535a527769c9dfe9ff5'


class R54Record(unittest.TestCase):
    def setUp(self):
        self.proof = json.loads((ROOT / 'native/R54-validation.json').read_text())

    def test_record_describes_the_R54_portal_and_web_changes(self):
        self.assertEqual(self.proof['release'], RELEASE)
        self.assertIn('WebUI', self.proof['change'])
        self.assertEqual(self.proof['payload']['target_sha256'], PAYLOAD)
        self.assertEqual(self.proof['payload']['base_sha256'], BASE)
        self.assertEqual(self.proof['payload']['loader_sha256'], LOADER)
        self.assertEqual(self.proof['payload']['delta_sha256'], DELTA)
        self.assertEqual(self.proof['payload']['delta_bytes'], DELTA_BYTES)
        self.assertTrue(self.proof['payload']['delta_consumed_exactly'])

    def test_the_R54_base_is_what_R53_shipped(self):
        r53 = json.loads((ROOT / 'native/R53-validation.json').read_text())
        self.assertEqual(self.proof['payload']['base_sha256'], r53['payload']['target_sha256'])

    def test_the_R55_delta_names_this_release_as_its_base(self):
        r55 = json.loads((ROOT / 'native/R55-validation.json').read_text())
        self.assertEqual(r55['payload']['base_sha256'], self.proof['payload']['target_sha256'])
        # The two releases confirm each other: the R54 loader is the one the R55
        # preparer pins as its receipt, and the R54 record quotes that hash.
        self.assertIn(LOADER[:8], ' '.join(self.proof['proved']))

    def test_patch_is_shipped_and_identified_by_hash(self):
        path = ROOT / PATCH
        self.assertTrue(path.exists(), 'la patch R54 deve essere conservata nel repository')
        self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(), PATCH_SHA)

    def test_source_parity_gap_stays_declared(self):
        # The public tree is not the build-area tree: saying so is part of the record.
        self.assertTrue(any('live.html' in line for line in self.proof['not_proved']))
        self.assertEqual(self.proof['payload']['runtime_md5'], RUNTIME_MD5)
        self.assertIn('come_verificare', self.proof)
        self.assertIn('uname', ' '.join(self.proof['come_verificare'].values()))


if __name__ == '__main__':
    unittest.main()
