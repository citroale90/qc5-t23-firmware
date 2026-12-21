"""R52 readiness gate: three advancing video samples over at least 1,5 s."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
ACTUATORS = ROOT / 'native/media/native-integrated/native-features/native-actuators'


class VideoGate(unittest.TestCase):
    def test_advancing_samples_and_reset_rules(self):
        with tempfile.TemporaryDirectory(prefix='qc5-gate-') as tmp:
            binary = Path(tmp) / 'test-video-gate'
            compiled = subprocess.run(
                ['cc', '-std=c11', '-O1', '-g', '-UNDEBUG',
                 '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                 '-I', str(ACTUATORS), str(ROOT / 'tests/video_gate_driver.c'),
                 '-o', str(binary)], capture_output=True)
            self.assertEqual(compiled.returncode, 0, compiled.stderr.decode())
            self.assertTrue(binary.is_file(), 'compilation produced no binary')
            output = subprocess.check_output([str(binary)], text=True, timeout=15)
        self.assertIn('checks=28', output)
        self.assertIn('stall resets', output)


if __name__ == '__main__':
    unittest.main()
