"""Run actual firmware storage/routes against a fault-injecting host filesystem.

The host substitutes Arduino transport/FS and digest, not the service logic.
This does not replace an on-device integration or power-loss test.
"""
from pathlib import Path
import subprocess
import tempfile
import unittest


class DataServiceTests(unittest.TestCase):
    def test_space_checks(self):
        root=Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as folder:
            binary=Path(folder)/'space.exe'
            result=subprocess.run(['g++','-std=c++11','-O2','-Wall','-Wextra',
                                   '-I',str(root/'tools/host'),'-I',str(root/'src'),
                                   str(root/'tools/native_filesystem_space.cpp'),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            run=subprocess.run([str(binary)],capture_output=True,text=True)
            self.assertEqual(run.returncode,0,run.stdout+run.stderr)
            print(run.stdout,end='')

    def test_download_sink_limits(self):
        root=Path(__file__).resolve().parents[1]
        source=(root/'src/main.cpp').read_text(encoding='utf8')
        start=source.index('class JsonDownloadSink:')
        sink=source[start:source.index('static bool fetchJson(',start)]
        with tempfile.TemporaryDirectory() as folder:
            (Path(folder)/'json-sink-under-test.h').write_text(sink,encoding='utf8')
            binary=Path(folder)/'sink.exe'
            result=subprocess.run(['g++','-std=c++11','-O2','-Wall','-Wextra',
                                   '-I',folder,'-I',str(root/'tools/host'),'-I',str(root/'src'),
                                   str(root/'tools/native_json_sink.cpp'),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            run=subprocess.run([str(binary)],capture_output=True,text=True)
            self.assertEqual(run.returncode,0,run.stdout+run.stderr)
            print(run.stdout,end='')

    def test_actual_service(self):
        root=Path(__file__).resolve().parents[1]
        for limit in [32,64]:
            with self.subTest(limit=limit),tempfile.TemporaryDirectory() as folder:
                binary=Path(folder)/'service.exe'
                result=subprocess.run(['g++','-std=c++11','-O2','-Wall','-Wextra',
                                       '-DC3_DATASET_LIMIT='+str(limit),
                                       '-I',str(root/'tools/host'),'-I',str(root/'src'),
                                       str(root/'tools/native_data_service.cpp'),'-o',str(binary)],capture_output=True,text=True)
                self.assertEqual(result.returncode,0,result.stderr)
                run=subprocess.run([str(binary)],capture_output=True,text=True)
                self.assertEqual(run.returncode,0,run.stdout+run.stderr)
                print(run.stdout,end='')


if __name__=='__main__':unittest.main()
