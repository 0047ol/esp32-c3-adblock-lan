"""Verify real merge output/failure semantics and measure avoided Flash reads."""
from pathlib import Path
import subprocess
import tempfile
import unittest


class ReportIndexTests(unittest.TestCase):
    def test_report_index(self):
        root=Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as folder:
            binary=Path(folder)/'report-index.exe'
            build=subprocess.run(['g++','-std=c++11','-O2','-Wall','-Wextra',
                '-I',str(root/'tools/host'),'-I',str(root/'src'),
                str(root/'tools/native_report_index.cpp'),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(build.returncode,0,build.stderr)
            run=subprocess.run([str(binary)],capture_output=True,text=True)
            self.assertEqual(run.returncode,0,run.stdout+run.stderr)
            print(run.stdout,end='')
