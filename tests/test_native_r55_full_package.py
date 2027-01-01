"""R55 is asserted from its own record, not from the working tree.

The strongest item here is a hardware cross-check: the runtime region of the payload
rebuilt offline equals /dev/mtd0ro of four cameras already running R55. Everything
else the repository cannot yet prove - toolchain gate, cold install, source parity -
is asserted to stay declared.
"""
import hashlib
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
RELEASE = 'QC5-7.3.1-R55'
PAYLOAD = '77cfdec89291bbc20a52b26b6d72bfc95282b1e59024747cf8dd17c987d42100'
BASE = 'baebefec6aead323ab7de5ff137c74da4c802d64ba5716098652f523d8bbe0ba'
LOADER = '40c5e833a5caa1b4243b312080fd92b9e31eb37ea35b57e80c20088a73d12145'
DELTA = 'fdf882dfa4b7af706c0fb80f154599a0b6d50a90d8523aca570c109ea9881f9b'
DELTA_BYTES = 1449472
RUNTIME_MD5 = 'f91fbb1966ad311a9fb44bc0a1401e60'
ENV_TEMPLATE = 'ca84ea48c44918e78ab346c899b549371ff961ba54f1dc5fc3985c7f14e89bb3'
PREPARER = '0b5dbb1141f09e9724991ad59eefba3094f45fe99585f57539535f89a27f0cce'
ASSET_SHA = 'b217d1525576f304eafa67b729701786933452b1c3dbd757647ce05d2e71ff25'
PATCH = 'native/patches/RTSP-R55.patch'
PATCH_SHA = '19b40608c04ce91c940afaa0f0ecf17af2f1a1f32028b82237a143f1320aed9c'


class R55Record(unittest.TestCase):
    def setUp(self):
        self.proof = json.loads((ROOT / 'native/R55-validation.json').read_text())

    def test_record_describes_the_R55_rtsp_change(self):
        self.assertEqual(self.proof['release'], RELEASE)
        self.assertEqual(self.proof['status'], 'stable')
        self.assertEqual(self.proof['promossa_il'], '2027-01-01')
        # Promotion must not launder the open items: the reason field has to name them.
        why = self.proof['perche_stabile']
        self.assertIn('cancello formale', why)
        self.assertIn('installazione a freddo', why)
        self.assertIn('RTSP', self.proof['change'])
        self.assertEqual(self.proof['payload']['target_sha256'], PAYLOAD)
        self.assertEqual(self.proof['payload']['base_sha256'], BASE)
        self.assertEqual(self.proof['payload']['loader_sha256'], LOADER)
        self.assertEqual(self.proof['payload']['delta_bytes'], DELTA_BYTES)
        self.assertEqual(self.proof['payload']['delta_sha256'], DELTA)
        self.assertTrue(self.proof['payload']['delta_consumed_exactly'])

    def test_R53_declares_itself_superseded_by_this_release(self):
        r53 = json.loads((ROOT / 'native/R53-validation.json').read_text())
        self.assertEqual(r53['superseded_by'], RELEASE)
        self.assertEqual(r53['status'], 'pre-release')

    def test_the_chain_runs_R53_to_R54_to_R55(self):
        r53 = json.loads((ROOT / 'native/R53-validation.json').read_text())
        r54 = json.loads((ROOT / 'native/R54-validation.json').read_text())
        self.assertEqual(r54['payload']['target_sha256'], self.proof['payload']['base_sha256'])
        self.assertEqual(r53['payload']['target_sha256'], r54['payload']['base_sha256'])

    def test_runtime_fingerprint_is_recorded_for_live_verification(self):
        # uname -r is identical across native releases, so the flash digest is the
        # only way to tell releases apart on an installed camera.
        self.assertEqual(self.proof['payload']['runtime_md5'], RUNTIME_MD5)
        self.assertTrue(any('/dev/mtd0ro' in line for line in self.proof['proved']))

    def test_loader_and_env_policy_are_unchanged(self):
        self.assertTrue(any('primi 64 byte identici' in line for line in self.proof['proved']))
        self.assertIn(ENV_TEMPLATE[:8], ' '.join(self.proof['proved']))

    def test_preparer_continuity_is_recorded_with_its_limit(self):
        asset = self.proof['artefatto_pubblicato']
        self.assertEqual(asset['preparer_sha256'], PREPARER)
        self.assertEqual(asset['preparer_bytes'], 86224)
        self.assertIn('non il binario qualificato', asset['avvertenza_preparer'])
        self.assertIn('kit per QC5 standard', asset['avvertenza_varianti'])
        self.assertEqual(asset['zip_sha256'], ASSET_SHA)
        self.assertTrue(any('identico byte per byte' in line for line in self.proof['proved']))

    def test_the_defect_that_cost_a_boot_is_now_prevented_automatically(self):
        risks = ' '.join(block['rischio'] for block in self.proof['difetti_prevenuti'])
        self.assertIn('righe 36 e 64', risks)
        self.assertIn('qc5-run', risks)
        self.assertIn('ir.delta', risks)

    def test_open_boundaries_stay_declared(self):
        text = ' '.join(self.proof['not_proved'])
        self.assertIn('c913b5eb', text)          # toolchain gate unmet
        self.assertIn('installazione a freddo', text)
        self.assertIn('live.html', text)         # source parity not reached
        self.assertIn('regola_pin_del_repository', self.proof)

    def test_patches_are_shipped_and_identified_by_hash(self):
        path = ROOT / PATCH
        self.assertTrue(path.exists())
        self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(), PATCH_SHA)
        self.assertTrue((ROOT / 'native/patches/Web-R54.patch').exists())


if __name__ == '__main__':
    unittest.main()
