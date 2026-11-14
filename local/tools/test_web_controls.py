"""Run the actual rule/client handlers with transport and storage fault injection."""
from pathlib import Path
import re
import subprocess
import tempfile
import unittest


class WebControlsTests(unittest.TestCase):
    def test_actual_handlers(self):
        root=Path(__file__).resolve().parents[1]
        main=(root/'src/main.cpp').read_text(encoding='utf8')
        names=['loadCustom','isBannedIP','isAllowedIP','loadClientAccess','shouldBlockClient']
        functions=[]
        for name in names:
            match=re.search(r'^static[^\n]*\b'+name+r'\([^\n]*\)\s*\{',main,re.M)
            self.assertIsNotNone(match,name)
            start=match.start();pos=main.index('{',start)+1;depth=1
            while depth:
                depth+=(main[pos]=='{')-(main[pos]=='}');pos+=1
            functions.append(main[start:pos])
        with tempfile.TemporaryDirectory() as folder:
            header=Path(folder)/'controls-under-test.h';binary=Path(folder)/'controls.exe'
            header.write_text('\n'.join(functions)+'\n#include "web_controls.h"\n',encoding='utf8')
            run=subprocess.run(['g++','-std=c++11','-O2','-Wall','-Wextra','-I',str(folder),'-I',str(root/'tools/host'),'-I',str(root/'src'),str(root/'tools/native_controls.cpp'),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(run.returncode,0,run.stderr)
            run=subprocess.run([str(binary)],capture_output=True,text=True)
            self.assertEqual(run.returncode,0,run.stdout+run.stderr)
            print(run.stdout,end='')


if __name__=='__main__':unittest.main()
