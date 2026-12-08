"""Exercise hardware metric percentages, sampling and counter wraparound."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


@unittest.skipUnless(shutil.which('g++'), 'native g++ required')
class LoadMathTests(unittest.TestCase):
    def test_metric_math(self):
        project = Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as folder:
            exe=Path(folder)/('metrics.exe' if os.name=='nt' else 'metrics')
            result=subprocess.run(['g++','-std=c++11','-O2','-Wall','-Wextra','-Werror',
                                   '-I',str(project/'src'),str(project/'tools/native_load_math.cpp'),
                                   '-o',str(exe)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            result=subprocess.run([str(exe)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
