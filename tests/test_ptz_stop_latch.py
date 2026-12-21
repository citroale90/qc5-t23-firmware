"""R52 STOP ownership: one stop per latched fault, error and position rules."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
ACTUATORS = ROOT / 'native/media/native-integrated/native-features/native-actuators'


class StopLatch(unittest.TestCase):
    def test_one_stop_per_latched_fault(self):
        with tempfile.TemporaryDirectory(prefix='qc5-stop-') as tmp:
            binary = Path(tmp) / 'test-stop-latch'
            compiled = subprocess.run(
                ['cc', '-std=c11', '-O1', '-g', '-UNDEBUG',
                 '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                 '-I', str(ACTUATORS), str(ROOT / 'tests/ptz_stop_latch_driver.c'),
                 '-o', str(binary)], capture_output=True)
            self.assertEqual(compiled.returncode, 0, compiled.stderr.decode())
            self.assertTrue(binary.is_file(), 'compilation produced no binary')
            output = subprocess.check_output([str(binary)], text=True, timeout=15)
        self.assertIn('Single stop on a latched fault', output)
        self.assertIn('checks=20', output)


if __name__ == '__main__':
    unittest.main()
