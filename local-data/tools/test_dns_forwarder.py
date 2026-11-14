"""Exercise the actual firmware DNS failover core with deterministic transport faults."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


class DnsForwarderTests(unittest.TestCase):
    def test_actual_forwarder(self):
        root = Path(__file__).resolve().parents[1]
        compiler = os.environ.get('CXX') or shutil.which('g++') or shutil.which('clang++')
        self.assertIsNotNone(compiler, 'native C++ compiler is required')
        with tempfile.TemporaryDirectory() as folder:
            binary = Path(folder)/('dns-forwarder.exe' if os.name == 'nt' else 'dns-forwarder')
            built = subprocess.run([compiler, '-std=c++11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
                                    '-I', str(root/'src'), str(root/'tools/native_dns_forwarder.cpp'),
                                    '-o', str(binary)], capture_output=True, text=True)
            self.assertEqual(built.returncode, 0, built.stdout+built.stderr)
            tested = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
            self.assertEqual(tested.returncode, 0, tested.stdout+tested.stderr)
            self.assertEqual(tested.stdout.count('PASS '), 11, tested.stdout)
            print(tested.stdout, end='')


if __name__ == '__main__':
    unittest.main()
