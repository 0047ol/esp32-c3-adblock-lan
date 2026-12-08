"""Validate metadata parsing using the same header as firmware."""
from pathlib import Path
import subprocess
import tempfile
import unittest


class DataFieldsTests(unittest.TestCase):
    def test_validation(self):
        root=Path(__file__).resolve().parents[1]
        source=r'''
#include "data_fields.h"
#include <cassert>
#include <string>
int main(){
 auto parse=[](const char* s){DataFields::Values fields;return DataFields::Parser(s,strlen(s)).read(fields);};
 for(const char* s:{"{\"name\":\"ok\",\"slug\":\"sensor-1\"}","{\"enabled\":false}","{\"name\":\"\\u4e2d\\ud83d\\ude00\"}"})assert(parse(s));
 for(const char* s:{"{}","{\"name\":\"a\",\"name\":\"b\"}","{\"other\":true}","{\"enabled\":1}","{\"name\":\"\\u0000\"}","{\"name\":\"\\ud800\"}"})assert(!parse(s));
 for(const char* s:{"../x","UPPER","a/b","a.json","-x","", "x?y"})assert(!DataFields::slug(s));
 assert(DataFields::slug("sensor-1_2"));assert(!DataFields::slug(std::string(33,'a').c_str()));
 assert(DataFields::label("" ,true));assert(!DataFields::label(""));assert(!DataFields::label(" space"));
 assert(DataFields::label(std::string(24,'a').c_str()));assert(!DataFields::label(std::string(25,'a').c_str()));
 assert(DataFields::label("\xe4\xb8\xad\xf0\x9f\x98\x80"));
 for(const char* s:{"\xc0\x80","\xed\xa0\x80","\xf4\x90\x80\x80","\xe4\xb8", "a\n"})assert(!DataFields::label(s));
 auto source=[](const char* s){DataFields::Source value;return DataFields::Parser(s,strlen(s)).readSource(value);};
 for(const char* s:{"{\"url\":\"\",\"seconds\":1}","{\"seconds\":2592000,\"url\":\"https://example.test/a?b=1\"}","{\"url\":\"http://192.0.2.1:8000/x\",\"seconds\":90}","{\"mode\":\"manual\",\"url\":\"\",\"seconds\":86400}","{\"mode\":\"remote\",\"url\":\"https://example.test\",\"seconds\":30}","{\"mode\":\"post\",\"url\":\"\",\"seconds\":86400,\"key\":\"0123456789abcdef\"}"})assert(source(s));
 for(const char* s:{"{}","{\"url\":\"https://a\"}","{\"url\":\"https://a\",\"seconds\":0}","{\"url\":\"https://a\",\"seconds\":2592001}","{\"url\":\"https://a\",\"seconds\":1.5}","{\"url\":\"https://a\",\"seconds\":1e2}","{\"url\":\"https://a\",\"seconds\":-1}","{\"url\":\"https://a\",\"seconds\":1,\"seconds\":2}","{\"url\":\"ftp://a\",\"seconds\":1}","{\"url\":\"https:///a\",\"seconds\":1}","{\"url\":\"https://a\\u0000b\",\"seconds\":1}","{\"mode\":\"remote\",\"url\":\"\",\"seconds\":1}","{\"mode\":\"other\",\"url\":\"\",\"seconds\":1}"})assert(!source(s));
}
'''
        with tempfile.TemporaryDirectory() as folder:
            path=Path(folder)/'fields.cpp';binary=Path(folder)/'fields.exe';path.write_text(source,encoding='utf8')
            build=subprocess.run(['g++','-std=c++11','-O2','-I',str(root/'src'),str(path),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(build.returncode,0,build.stderr)
            run=subprocess.run([str(binary)],capture_output=True,text=True)
            self.assertEqual(run.returncode,0,run.stderr)


if __name__=='__main__':unittest.main()
