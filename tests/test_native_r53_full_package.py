"""R53 is asserted from its own record, never from the working-tree pins.

R53 changed one source file and was published as a locally assembled kit whose
preparer the repository could not reproduce byte for byte, so it cannot claim the
kit records in native/installer/common/. Following the R51->R52 rule, each release
test reads its own immutable record; a later re-pin must not break it.
"""
import hashlib
import importlib.util
import json
import re
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
COMMON = ROOT / 'native/installer/common'
SPEC = importlib.util.spec_from_file_location(
    'sdpkg', COMMON / 'build_sd_package.py')
sdpkg = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(sdpkg)

RELEASE = 'QC5-7.3.1-R53'
PAYLOAD = 'ea041c5d6a84f4325a152b753f3eb6387ed5345141ba4e802401de22113335df'
BASE_PAYLOAD = '9f4ff76ccd7305a0ede5b2bcf2d8cf5d214b122b6bb41374bf4cc90469e964d3'
LOADER = '5cec36916c57e4c61f6c104f0427ed389b2d4e4f90674d253806a6873c38e006'
PREPARER = 'a4f8c8568815cf88dc59feed3cb4703f9cd8e1f6e6aeb8b0bd5c5a402206d69a'
ASSET_SHA = '3d4ebc2c83c4fce17cf5e72e6bf724ce48701aa5cc594f3b3c5359981e89d7ef'
PATCHED = 'media/native-integrated/native-services/settings-http.h'
PATCHED_SHA = 'e367df3686fe38050b59e38fd1340dcfc87f5c30632368f6035248ae6690ffb3'
GENERATED_PINS = ['installer/release.generated.h', 'installer/common/release.generated.h']


def pin_of(path):
    text = path.read_text()
    match = re.fullmatch(r'#define QTU_PAYLOAD_SHA_BYTES \{(.+)\}\n', text)
    if not match:
        raise AssertionError('unexpected release pin format in ' + str(path))
    return bytes(int(v, 16) for v in match.group(1).split(','))


class R53Record(unittest.TestCase):
    def setUp(self):
        self.proof = json.loads((ROOT / 'native/R53-validation.json').read_text())
        self.native_manifest = json.loads((ROOT / 'native/SOURCE-MANIFEST.json').read_text())

    def test_record_describes_the_R53_daynight_fix(self):
        self.assertEqual(self.proof['release'], RELEASE)
        self.assertEqual(self.proof['status'], 'pre-release')
        self.assertIn('senza microSD', self.proof['change'])
        self.assertEqual(self.proof['patch'],
                         'native-services/settings-http.h, applicata a native/' + PATCHED)

    def test_payload_is_the_R52_base_plus_the_consumed_delta(self):
        self.assertEqual(self.proof['payload']['target_sha256'], PAYLOAD)
        self.assertEqual(self.proof['payload']['base_sha256'], BASE_PAYLOAD)
        self.assertEqual(self.proof['payload']['loader_sha256'], LOADER)
        self.assertTrue(self.proof['payload']['delta_consumed_exactly'])

    def test_the_delta_base_is_what_R52_shipped(self):
        # A delta aimed at the wrong base would write a payload no camera has.
        r52 = json.loads((ROOT / 'native/R52-validation.json').read_text())
        self.assertEqual(self.proof['payload']['base_sha256'], r52['native_payload_sha256'])
        kit = json.loads((COMMON / 'SOURCE-MANIFEST.json').read_text())
        self.assertEqual(self.proof['payload']['base_sha256'], kit['native_image_sha256'])

    def test_the_R53_source_change_is_recorded_in_the_manifest(self):
        entry = self.native_manifest['files'][PATCHED]
        self.assertEqual(hashlib.sha256((ROOT / 'native' / PATCHED).read_bytes()).hexdigest(),
                         entry['sha256'])
        self.assertEqual(entry['sha256'], PATCHED_SHA)
        self.assertEqual(entry['deployed_release'], RELEASE)
        self.assertTrue(entry['post_R53_daynight_without_sd'])
        # source_sha256 keeps the untouched baseline so the change stays traceable.
        self.assertNotEqual(entry['sha256'], entry['source_sha256'])

    def test_generated_pins_stay_the_record_of_the_last_qualified_kit(self):
        # build_preparer.py rewrites these from --payload, so a release that is
        # not qualified in-tree must not move them: three manifest entries pin
        # their exact bytes and a factory install trusts them.
        self.assertEqual(self.native_manifest['release'], RELEASE)
        for relative in GENERATED_PINS:
            with self.subTest(path=relative):
                path = ROOT / 'native' / relative
                self.assertEqual(
                    hashlib.sha256(path.read_bytes()).hexdigest(),
                    self.native_manifest['files'][relative]['sha256'])
                self.assertEqual(pin_of(path).hex(), BASE_PAYLOAD)
        self.assertEqual(pin_of(COMMON / 'release.generated.h').hex(),
                         json.loads((COMMON / 'SOURCE-MANIFEST.json').read_text()
                                    )['native_image_sha256'])

    def test_installer_template_checks_the_preparer_twice_with_one_value(self):
        # The R53 kit aborted a cold install with HASH_MISMATCH because a kit
        # assembler updated only the first of these two checks. The template
        # cannot produce that split: both lines carry the same placeholder.
        text = (COMMON / 'run.sh.in').read_text()
        tokens = re.findall(r'check "\$(?:P|RAM)/prepare" @([A-Z_]+)@', text)
        self.assertEqual(len(tokens), 2)
        self.assertEqual(set(tokens), {'PREPARE_SHA'})
        rendered = sdpkg.render(text, {name: name.lower() for name in
                                       re.findall(r'@([A-Z_]+)@', text)})
        values = re.findall(r'check "\$(?:P|RAM)/prepare" (\S+)', rendered.decode())
        self.assertEqual(len(values), 2)
        self.assertEqual(len(set(values)), 1)
        # and the assembler takes that single value from the packaged binary
        assembler = (COMMON / 'build_sd_package.py').read_text()
        self.assertIn("PREPARE_SHA=sha((kit/'prepare').read_bytes())", assembler)

    def test_published_asset_is_identified_by_hash(self):
        asset = self.proof['artefatto_pubblicato']
        self.assertEqual(asset['zip_sha256'], ASSET_SHA)
        self.assertEqual(asset['preparer_sha256'], PREPARER)
        self.assertEqual(asset['preparer_bytes'], 86224)
        self.assertIn('non qualificato', asset['avvertenza'])

    def test_the_kit_defect_that_cost_a_boot_is_recorded(self):
        blocks = self.proof['difetti_corretti']
        self.assertEqual(len(blocks), 1)
        block = blocks[0]
        self.assertIn('HASH_MISMATCH', block['sintomo'])
        self.assertIn('riga 36', block['causa'])
        self.assertIn('riga 64', block['causa'])
        self.assertIn('nessun danno', block['effetto'])
        self.assertIn(ASSET_SHA, block['asset_ripubblicato'])

    def test_field_evidence_is_a_receipt_not_an_inference(self):
        field = self.proof['field_qualification']
        # The delta path is proved by the loader receipt, not by uname, which is
        # identical across releases.
        self.assertEqual(field['delta_update']['receipt_payload'], PAYLOAD)
        self.assertRegex(field['delta_update']['param_md5_before_and_after'],
                         r'^[0-9a-f]{32}$')
        self.assertEqual(field['delta_update']['ssh_host_key'], 'invariata')
        cold = field['cold_install']
        self.assertEqual(cold['original_1_md5'], cold['original_2_md5'])
        self.assertEqual(cold['param_md5_live'], cold['param_md5_inside_backup'])
        self.assertIn('QC5_UNIT_PAIR_PREPARED independent_reads=2 no_flash_writes=1',
                      cold['prepare_log'])

    def test_qualification_boundary_stays_explicit(self):
        self.assertTrue(any('byte per byte' in line for line in self.proof['not_proved']))
        self.assertTrue(any('daynight_auto_driver' in line for line in self.proof['not_proved']))
        self.assertIn('regola_pin_del_repository', self.proof)


if __name__ == '__main__':
    unittest.main()
