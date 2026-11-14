"""Compile and exercise the firmware's streaming parser and external sort."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


@unittest.skipUnless(shutil.which('g++'), 'native g++ required')
class BlocklistTests(unittest.TestCase):
    def test_native_parser_and_sort(self):
        project = Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as directory:
            exe = Path(directory) / ('blocklist.exe' if os.name == 'nt' else 'blocklist')
            result = subprocess.run(['g++', '-std=c++11', '-O2', '-Wall', '-Wextra', '-Werror',
                                     '-I', str(project/'src'), str(project/'tools/native_blocklist.cpp'),
                                     '-o', str(exe)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            result = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
