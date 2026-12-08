"""Exercise the actual connection scheduler without HTTP/FS substitutes."""
from pathlib import Path
import subprocess
import tempfile
import unittest


class PendingClientTests(unittest.TestCase):
    def test_pending_sockets(self):
        source = Path(__file__).with_name('native_pending_clients.cpp')
        with tempfile.TemporaryDirectory() as folder:
            binary = Path(folder) / 'pending.exe'
            build = subprocess.run(['g++', '-std=c++14', '-O2', '-Wall', '-Wextra',
                                    str(source), '-o', str(binary)], capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(binary)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            print(run.stdout, end='')
