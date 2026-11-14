"""Guard no-op writes and atomic replacement under storage/allocation faults."""
from pathlib import Path
import subprocess
import tempfile
import unittest


class TextStorageTests(unittest.TestCase):
    def test_storage_failures(self):
        root=Path(__file__).resolve().parents[1]
        source=r'''
#include "text_storage.h"
#include <cassert>
int main(){
 LittleFS.files["/settings.cfg"]="original";auto before=LittleFS.files;
 HostStringFaults::failNextConcat=true;assert(!TextStorage::replace("/settings.cfg","new"));assert(LittleFS.files==before);
 LittleFS.shortWrite=true;assert(!TextStorage::replace("/settings.cfg","new"));LittleFS.shortWrite=false;assert(LittleFS.files==before);
 LittleFS.failRename=true;assert(!TextStorage::replace("/settings.cfg","new"));assert(LittleFS.files==before);
 assert(TextStorage::replace("/settings.cfg","original"));LittleFS.failRename=false;
 LittleFS.capacity=LittleFS.usedBytes();assert(TextStorage::replace("/settings.cfg","original"));assert(!TextStorage::replace("/settings.cfg","new"));assert(LittleFS.files==before);
 LittleFS.capacity=0x150000;assert(TextStorage::replace("/settings.cfg","new"));assert(LittleFS.files["/settings.cfg"]=="new"&&!LittleFS.exists("/settings.cfg.tmp"));
 assert(!TextStorage::replace("","invalid")&&!TextStorage::replace("relative","invalid"));
}
'''
        with tempfile.TemporaryDirectory() as folder:
            file=Path(folder)/'storage.cpp';binary=Path(folder)/'storage.exe';file.write_text(source,encoding='utf8')
            build=subprocess.run(['g++','-std=c++11','-O2','-Wall','-Wextra','-Werror','-I',str(root/'tools/host'),'-I',str(root/'src'),str(file),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(build.returncode,0,build.stderr)
            run=subprocess.run([str(binary)],capture_output=True,text=True)
            self.assertEqual(run.returncode,0,run.stderr)


if __name__=='__main__':unittest.main()
