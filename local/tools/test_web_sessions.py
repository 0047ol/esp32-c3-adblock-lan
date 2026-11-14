"""Compile and exercise actual login/session/logout handlers without a device."""
from pathlib import Path
import subprocess
import tempfile
import unittest


class WebSessionsTests(unittest.TestCase):
    def test_actual_handlers(self):
        root=Path(__file__).resolve().parents[1]
        main=(root/'src/main.cpp').read_text(encoding='utf8')
        source=main[main.index('static constexpr unsigned WEB_SESSION_COUNT='):main.index('static bool requireReadAuth()')]
        with tempfile.TemporaryDirectory() as folder:
            temp=Path(folder)
            (temp/'sessions-under-test.h').write_text(source,encoding='utf8')
            binary=temp/'sessions.exe'
            result=subprocess.run(['g++','-std=c++11','-O2','-Wall','-Wextra','-I',str(temp),'-I',str(root/'tools/host'),'-I',str(root/'src'),str(root/'tools/native_sessions.cpp'),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            result=subprocess.run([str(binary)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            print(result.stdout,end='')


if __name__=='__main__':unittest.main()
