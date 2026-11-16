"""Run firmware's network parser and persistence state machine with NVS faults."""
from pathlib import Path
import os, shutil, subprocess, tempfile, unittest
class NetworkSettingsTests(unittest.TestCase):
    def test_actual_http_and_timer(self):
        root=Path(__file__).resolve().parents[1]
        with tempfile.TemporaryDirectory() as directory:
            binary=Path(directory)/'network-web.exe'
            p=subprocess.run(['g++','-std=c++14','-O2','-UNDEBUG','-Wall','-Wextra','-I',str(root/'tools/host'),'-I',str(root/'src'),str(root/'tools/native_network_web.cpp'),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(p.returncode,0,p.stdout+p.stderr)
            p=subprocess.run([str(binary)],capture_output=True,text=True,timeout=30)
            self.assertEqual(p.returncode,0,p.stdout+p.stderr)
            print(p.stdout,end='')

    def test_actual_core(self):
        root=Path(__file__).resolve().parents[1]
        compiler=os.environ.get('CXX') or shutil.which('g++') or shutil.which('clang++')
        self.assertIsNotNone(compiler)
        with tempfile.TemporaryDirectory() as directory:
            binary=Path(directory)/('network.exe' if os.name=='nt' else 'network')
            p=subprocess.run([compiler,'-std=c++11','-O2','-UNDEBUG','-Wall','-Wextra','-Werror','-I',str(root/'src'),str(root/'tools/native_network_settings.cpp'),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(p.returncode,0,p.stdout+p.stderr)
            p=subprocess.run([str(binary)],capture_output=True,text=True,timeout=30)
            self.assertEqual(p.returncode,0,p.stdout+p.stderr)
            self.assertEqual(p.stdout.count('PASS '),9,p.stdout)
            print(p.stdout,end='')

    def test_writes_are_bounded_and_authenticated(self):
        root=Path(__file__).resolve().parents[1]
        main=(root/'src/main.cpp').read_text('utf8')
        web=(root/'src/network_web.h').read_text('utf8')
        self.assertIn('"/api/network",192,requireAuth,routeNetworkWrite,jsonProgress',main)
        self.assertIn('if(!requireReadAuth())return;',web)
        self.assertIn('if(!requireAuth())return;',web)
        self.assertIn('revision!=networkConfig.revision()',web)
        self.assertIn('networkTick();',main)
        self.assertNotIn('LittleFS',web)
if __name__=='__main__':unittest.main()
