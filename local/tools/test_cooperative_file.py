from pathlib import Path
import subprocess,tempfile,unittest

class CooperativeFileTests(unittest.TestCase):
    def test_fixed_length_stream_and_failures(self):
        root=Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as directory:
            target=Path(directory)/'file-stream.exe'
            build=subprocess.run(['g++','-std=c++14','-O2','-Wall','-Wextra','-Werror',str(root/'tools/native_cooperative_file.cpp'),'-o',str(target)],capture_output=True,text=True)
            self.assertEqual(build.returncode,0,build.stderr)
            run=subprocess.run([str(target)],capture_output=True,text=True)
            self.assertEqual(run.returncode,0,run.stdout+run.stderr)

if __name__=='__main__':unittest.main()
