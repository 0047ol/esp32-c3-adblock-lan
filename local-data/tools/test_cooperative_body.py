from pathlib import Path
import subprocess
import tempfile
import unittest

class CooperativeBodyTests(unittest.TestCase):
    def test_header_reader(self):
        root=Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as directory:
            binary=Path(directory)/'header.exe'
            built=subprocess.run(['g++','-std=c++14','-O2','-Wall','-Wextra','-Werror','-I',str(root/'tools/host'),str(root/'tools/native_cooperative_header.cpp'),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(built.returncode,0,built.stderr)
            ran=subprocess.run([str(binary)],capture_output=True,text=True)
            self.assertEqual(ran.returncode,0,ran.stdout+ran.stderr)
            print(ran.stdout,end='')

    def test_slow_writer(self):
        root=Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as directory:
            binary=Path(directory)/'writer.exe'
            built=subprocess.run(['g++','-std=c++14','-O2','-Wall','-Wextra','-Werror','-I',str(root/'tools/host'),str(root/'tools/native_cooperative_write.cpp'),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(built.returncode,0,built.stderr)
            ran=subprocess.run([str(binary)],capture_output=True,text=True)
            self.assertEqual(ran.returncode,0,ran.stdout+ran.stderr)
            print(ran.stdout,end='')

    def test_delayed_input(self):
        root=Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as directory:
            binary=Path(directory)/'body.exe'
            built=subprocess.run(['g++','-std=c++14','-O2','-Wall','-Wextra','-Werror','-I',str(root/'tools/host'),str(root/'tools/native_cooperative_body.cpp'),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(built.returncode,0,built.stderr)
            ran=subprocess.run([str(binary)],capture_output=True,text=True)
            self.assertEqual(ran.returncode,0,ran.stdout+ran.stderr)
            print(ran.stdout,end='')

if __name__=='__main__':unittest.main()
