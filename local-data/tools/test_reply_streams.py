"""Check bounded response streams, byte order, short file, errors, and stalled peer expiry."""
from pathlib import Path
import subprocess
import tempfile
import unittest


class ReplyStreamTests(unittest.TestCase):
    def test_interleaved_short_writes_and_stalled_peer(self):
        source = Path(__file__).with_name('native_reply_streams.cpp')
        with tempfile.TemporaryDirectory() as folder:
            binary = Path(folder) / 'pending.exe'
            build = subprocess.run(['g++', '-std=c++14', '-O2', '-Wall', '-Wextra',
                                    str(source), '-o', str(binary)], capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(binary)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            print(run.stdout, end='')
