"""R52 binds a rebuilt preparer and the R52 loader to one payload, without a camera."""
import hashlib
import json
import re
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
COMMON = ROOT / 'native/installer/common'
PAYLOAD = '9f4ff76ccd7305a0ede5b2bcf2d8cf5d214b122b6bb41374bf4cc90469e964d3'
BASE_PAYLOAD = '68f2202b73df0e1af5897e7d93c3efea6127fc3e2d9c2baa6f40954387dcad15'
R51_PREPARER = 'ce30dd3df73381c6b6a822b2dcc23d64c1e098b4bc07a0283a16d8ba3adade2f'
LOADER = 'e83c5c20dbe5f3649538522c71a61df3ba30fffa2adaa1cf7bc2aaad3d9a1f17'


def pin_of(path):
    text = path.read_text()
    match = re.fullmatch(r'#define QTU_PAYLOAD_SHA_BYTES \{(.+)\}\n', text)
    if not match:
        raise AssertionError('unexpected release pin format in ' + str(path))
    return bytes(int(v, 16) for v in match.group(1).split(','))


class R52FullKit(unittest.TestCase):
    def test_preparer_and_loader_are_pinned_to_the_same_payload(self):
        # The R47 RC1 defect class: preparer and loader pinned a different image
        # than the one shipped, so a factory install refused the kit.
        self.assertEqual(pin_of(COMMON / 'release.generated.h').hex(), PAYLOAD)
        self.assertEqual(pin_of(ROOT / 'native/installer/release.generated.h').hex(), PAYLOAD)
        self.assertNotEqual(pin_of(COMMON / 'release.generated.h').hex(), BASE_PAYLOAD)

    def test_records_agree_on_the_shipped_payload_and_preparer(self):
        rebuild = json.loads((COMMON / 'REBUILD-VERIFICATION.json').read_text())
        extract = json.loads((COMMON / 'DIRECT-EXTRACT-VALIDATION.json').read_text())
        proof = json.loads((ROOT / 'native/R52-validation.json').read_text())
        self.assertTrue(rebuild['passed'] and extract['passed'] and rebuild['camera_accessed'] is False)
        self.assertEqual(rebuild['native_payload_sha256'], PAYLOAD)
        self.assertEqual(extract['native_payload_sha256'], PAYLOAD)
        self.assertEqual(proof['native_payload_sha256'], PAYLOAD)
        self.assertEqual(extract['loader_sha256'], LOADER)
        self.assertEqual(proof['loader_sha256'], LOADER)
        self.assertEqual(rebuild['preparer_sha256'], extract['shipped_preparer_sha256'])
        self.assertEqual(proof['preparer_sha256'], rebuild['preparer_sha256'])

    def test_toolchain_equivalence_gate_reproduces_the_shipped_R51_binaries(self):
        # Trusting a rebuild for a new payload requires proving the same builder
        # recreates the previous release byte-for-byte first.
        gate = json.loads((COMMON / 'REBUILD-VERIFICATION.json').read_text()
                          )['previous_release_rebuild_gate']
        self.assertTrue(gate['matches_shipped_R51_preparer'])
        self.assertEqual(gate['reproduced_preparer_sha256'], R51_PREPARER)
        self.assertEqual(gate['payload_rebuilt'], BASE_PAYLOAD)
        self.assertTrue(gate['matches_shipped_R51_ENV_template'])

    def test_builder_would_regenerate_exactly_the_committed_pin(self):
        generated = ('#define QTU_PAYLOAD_SHA_BYTES {' +
                     ','.join('0x' + PAYLOAD[n:n + 2] for n in range(0, 64, 2)) + '}\n')
        self.assertEqual((COMMON / 'release.generated.h').read_text(), generated)

    def test_common_manifest_and_release_fields_match_the_kit(self):
        manifest = json.loads((COMMON / 'SOURCE-MANIFEST.json').read_text())
        self.assertEqual(manifest['release'], 'QC5-R52-SD')
        self.assertEqual(manifest['native_image_sha256'], PAYLOAD)
        self.assertEqual(manifest['common_native_image_release'], 'r52-sd')
        for name, wanted in manifest['files'].items():
            with self.subTest(name=name):
                body = (COMMON / name).read_bytes()
                self.assertEqual(hashlib.sha256(body).hexdigest(), wanted)

    def test_shipped_instructions_identify_R52_and_not_R51(self):
        for name in ['LEGGIMI.txt', 'AVVIO-RAPIDO.txt']:
            text = (COMMON / name).read_text()
            self.assertIn('R52', text)
            self.assertNotIn('QC5 R51 STABILE', text)
        self.assertIn('R52', (COMMON / 'RIPRISTINO.txt').read_text())

    def test_validation_keeps_the_qualification_boundary_explicit(self):
        proof = json.loads((ROOT / 'native/R52-validation.json').read_text())
        self.assertTrue(proof['payload_origin']['matches_declared_target'])
        # The offline block describes how the kit was built, the field block below
        # describes what was observed on a unit afterwards: both stay true at once.
        self.assertFalse(proof['hardware']['new_physical_test_in_this_release'])
        self.assertFalse(proof['hardware']['hardware_record_supplied_with_the_R52_package'])
        self.assertFalse(proof['hardware']['cold_factory_install_of_this_payload_physically_repeated'])
        self.assertTrue(proof['hardware']['ptz_behaviour_observed_on_real_unit'])
        self.assertFalse(proof['offline']['camera_accessed'])
        self.assertFalse(proof['offline']['flash_written'])
        self.assertTrue(proof['offline']['host_tests'][
            'both_fail_when_the_R52_source_change_is_reverted'])
        self.assertTrue(any('repeated cold install is still not claimed' in line
                            for line in proof['limits']))

    def test_field_qualification_is_a_receipt_not_an_inference(self):
        field = json.loads((ROOT / 'native/R52-validation.json').read_text()
                          )['field_qualification']
        self.assertEqual(field['payload_sha256'], PAYLOAD)
        self.assertEqual(field['kernel_before'], '3.10.14__isvp_pike_1.0__')
        self.assertEqual(field['kernel_after'], '7.3.1-qc5-sd-tiny')
        self.assertFalse(field['boot_www_param_written'])
        self.assertTrue(field['recovery_set_archived_off_card'])
        # Three independent reads of the same 8 MiB must agree, or the backup is
        # not evidence of the state the installer found.
        reads = {field['pre_install_flash_md5_independent_read'],
                 field['camera_backup_original_1_md5'],
                 field['camera_backup_original_2_md5']}
        self.assertEqual(len(reads), 1)
        self.assertRegex(reads.pop(), r'^[0-9a-f]{32}$')
        self.assertRegex(field['factory_param_md5_before_and_after'], r'^[0-9a-f]{32}$')
        self.assertIn('done=256 requested=256', field['ptz'])

    def test_the_same_unit_carries_the_same_factory_PARAM_into_R53(self):
        # The unit updated to R53 is the one qualified here, and neither release
        # may write PARAM: a mismatch would mean one of the two receipts is wrong.
        r53 = json.loads((ROOT / 'native/R53-validation.json').read_text())
        r52 = json.loads((ROOT / 'native/R52-validation.json').read_text())['field_qualification']
        self.assertEqual(r53['field_qualification']['delta_update']['mac'], r52['factory_mac'])
        self.assertEqual(r53['field_qualification']['delta_update']['unit_uid'], r52['unit_uid'])
        self.assertEqual(r53['field_qualification']['delta_update']['param_md5_before_and_after'],
                         r52['factory_param_md5_before_and_after'])
        self.assertEqual(r52['payload_sha256'], r53['payload']['base_sha256'])

    def test_R52_source_rules_are_present_in_the_portal_headers(self):
        actuators = ROOT / 'native/media/native-integrated/native-features/native-actuators'
        gate = (actuators / 'video-gate.h').read_text()
        self.assertIn('q75_observe', gate)
        self.assertIn('1500000', gate)
        controller = (actuators / 'ptz-controller.h').read_text()
        self.assertIn('Never enqueue another STOP', controller)
        self.assertIn('QPT_STOP', controller)


if __name__ == '__main__':
    unittest.main()
