"""Test the actual received-image validator used before OTA activation."""
from pathlib import Path
import subprocess
import tempfile
import unittest


class FirmwareImageTests(unittest.TestCase):
    def test_envelope(self):
        root=Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as directory:
            binary=Path(directory)/'image.exe'
            build=subprocess.run(['g++','-std=c++11','-O2','-Wall','-Wextra','-Werror',str(root/'tools/native_firmware_image.cpp'),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(build.returncode,0,build.stderr)
            result=subprocess.run([str(binary)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            print(result.stdout,end='')


if __name__=='__main__':unittest.main()
