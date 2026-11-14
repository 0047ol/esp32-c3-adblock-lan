"""Check real streaming JSON generation and bounded response chunks."""
from pathlib import Path
import json
import subprocess
import tempfile
import unittest


class JsonResponseTests(unittest.TestCase):
    def test_large_response(self):
        root=Path(__file__).resolve().parents[1]
        source=r'''
#include "json_response.h"
#include <cassert>
#include <iostream>
int main(){
 WebServer web;JsonResponse response(web);response.object();
 response.text("quote\"", "line\n\t\\\"\x01\xe4\xb8\xad");response.number("uptimeSeconds",uint64_t(6000000));
 response.decimal("cpu",NAN);response.decimal("percent",1.24,1);response.boolean("enabled",false);
 response.array("clients");
 for(unsigned i=0;i<96;++i){if(i)response.write(',');response.object();response.number("id",i);response.text("label",std::string(96,'x'));response.endObject();}
 response.endArray();response.array("custom");
 for(unsigned i=0;i<200;++i){if(i)response.write(',');response.quote(std::string(255,'a'));}
 response.endArray();response.endObject();response.finish();
 assert(web.status==200&&web.contentLength==CONTENT_LENGTH_UNKNOWN&&web.maxChunk<=512&&web.chunks>120);
 std::cout<<web.response.c_str();
}
'''
        with tempfile.TemporaryDirectory() as folder:
            file=Path(folder)/'json.cpp';binary=Path(folder)/'json.exe';file.write_text(source,encoding='utf8')
            run=subprocess.run(['g++','-std=c++11','-O2','-Wall','-Wextra','-Werror','-I',str(root/'tools/host'),'-I',str(root/'src'),str(file),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(run.returncode,0,run.stderr)
            run=subprocess.run([str(binary)],capture_output=True)
            self.assertEqual(run.returncode,0,run.stderr.decode(errors='replace'))
            body=json.loads(run.stdout);self.assertEqual(body['quote"'],'line\n\t\\"\x01中')
            self.assertEqual(body['uptimeSeconds'],6000000);self.assertIsNone(body['cpu']);self.assertEqual(body['percent'],1.2)
            self.assertFalse(body['enabled']);self.assertEqual(len(body['clients']),96);self.assertEqual(len(body['custom']),200)
            self.assertEqual(body['custom'][0],'a'*255)


if __name__=='__main__':unittest.main()
