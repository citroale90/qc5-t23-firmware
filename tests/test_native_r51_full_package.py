"""R51 is a historical release: check its own record, not the current tree pins.

The current-release pinning checks live with the active release
(test_native_r52_full_package.py). Keeping this file historical means a later
release cannot break it by re-pinning the kit.
"""
import json
import re
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
HEX64 = re.compile(r'[0-9a-f]{64}')
PAYLOAD = '68f2202b73df0e1af5897e7d93c3efea6127fc3e2d9c2baa6f40954387dcad15'
R49_PAYLOAD = 'ac1220920e9a78df523f81a8a9e34deae4b9addc59ac1b221306e7c5be0f4316'


class R51Record(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.proof = json.loads((ROOT / 'native/R51-validation.json').read_text())

    def test_record_describes_the_R51_full_kit(self):
        self.assertEqual(self.proof['release'], 'QC5-7.3.1-R51')
        self.assertEqual(self.proof['package_type'], 'complete extract-to-SD factory kit')
        self.assertEqual(self.proof['native_payload_sha256'], PAYLOAD)

    def test_payload_origin_is_the_published_R49_plus_R50_delta(self):
        origin = self.proof['payload_origin']
        self.assertEqual(origin['base_image_sha256'], R49_PAYLOAD)
        self.assertEqual(origin['base_release'], 'QC5-7.3.1-R49')
        self.assertTrue(origin['identical_to_R50_target'])
        self.assertTrue(origin['reconstruction_uses_only_published_assets'])
        for field in ('native_payload_sha256', 'loader_sha256', 'preparer_sha256',
                      'env_helper_sha256'):
            with self.subTest(field=field):
                self.assertRegex(self.proof[field], HEX64)
        # The R51 payload, loader, preparer and ENV helper are four distinct values.
        values = [self.proof[f] for f in ('native_payload_sha256', 'loader_sha256',
                                          'preparer_sha256', 'env_helper_sha256')]
        self.assertEqual(len(set(values)), 4)

    def test_offline_checks_and_toolchain_gate_are_recorded(self):
        offline = self.proof['offline']
        self.assertFalse(offline['camera_accessed'])
        self.assertFalse(offline['flash_written'])
        self.assertFalse(offline['SD_accessed'])
        self.assertTrue(offline['payload_reconstruction_verified'])
        self.assertTrue(offline['preparer_rebuilt_from_source_twice_identical'])
        self.assertTrue(offline['previous_release_rebuild_reproduces_shipped_R49_binaries'])
        self.assertEqual(offline['mips_preparer_cases_executed_under_qemu_mipsel'], 6)
        self.assertTrue(offline['cross_check_R49_preparer_rejects_R51_payload'])
        self.assertTrue(offline['loader_pin_matches_payload'])

    def test_physical_boundary_stays_explicit(self):
        hardware = self.proof['hardware']
        self.assertFalse(hardware['new_physical_test_in_this_release'])
        self.assertFalse(hardware['cold_factory_install_of_this_payload_physically_repeated'])
        self.assertTrue(
            hardware['payload_previously_qualified_on_hardware'].startswith('R49 to R50'))
        self.assertTrue(any('cold factory' in line.lower() for line in self.proof['limits']))

    def test_release_guide_and_kit_readme_document_R51(self):
        self.assertTrue((ROOT / 'docs/R51-release.md').is_file())
        readme = (ROOT / 'native/installer/common/README.md').read_text()
        self.assertIn('## R51 full factory kit for the R50 runtime', readme)


if __name__ == '__main__':
    unittest.main()
