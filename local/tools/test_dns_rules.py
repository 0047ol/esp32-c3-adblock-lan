"""Compile the actual firmware helpers and exercise domain and DNS boundaries."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


@unittest.skipUnless(shutil.which('g++'), 'native g++ required')
class DnsRulesTests(unittest.TestCase):
    def test_native_protocol_and_rules(self):
        project = Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as directory:
            executable = Path(directory) / ('dns-test.exe' if os.name == 'nt' else 'dns-test')
            compiled = subprocess.run(['g++', '-std=c++11', '-O2', '-Wall', '-Wextra', '-Werror',
                                      '-I', str(project / 'src'), str(project / 'tools/native_dns_rules.cpp'),
                                      '-o', str(executable)], capture_output=True, text=True)
            self.assertEqual(compiled.returncode, 0, compiled.stderr)
            result = subprocess.run([str(executable)], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == '__main__':
    unittest.main()
