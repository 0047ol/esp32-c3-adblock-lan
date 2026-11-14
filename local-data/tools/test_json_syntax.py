"""Compile the firmware's JSON syntax scanner for the host and check its behavior."""
import json
import os
import pathlib
import random
import shutil
import subprocess
import tempfile
import unittest


@unittest.skipUnless(shutil.which('g++'), 'native g++ is needed for JSON scanner tests')
class JsonSyntaxTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory()
        root = pathlib.Path(cls.directory.name)
        cls.executable = root / ('json-check.exe' if os.name == 'nt' else 'json-check')
        source = root / 'driver.cpp'
        source.write_text(r'''#include <iostream>
#include <string>
#include <cstring>
#include <algorithm>
#include "json_syntax.h"
struct Reader {
  const std::string& data;size_t chunk,position=0;
  Reader(const std::string& s,size_t n):data(s),chunk(n){}
  size_t read(uint8_t* out,size_t size){size_t n=std::min(size,std::min(chunk,data.size()-position));memcpy(out,data.data()+position,n);position+=n;return n;}
};
int main() {
  std::string line;
  while (std::getline(std::cin, line)) {
    std::string data;
    for (size_t i = 0; i + 1 < line.size(); i += 2)
      data.push_back(static_cast<char>(std::stoi(line.substr(i, 2), nullptr, 16)));
    bool expected=LanJson::JsonSyntax::valid(data.data(),data.size());
    for(size_t chunk:{size_t(1),size_t(7),size_t(255),size_t(256),size_t(1024)}){
      Reader reader(data,chunk);
      if(LanJson::JsonSyntax::validStream(reader,data.size())!=expected)return 2;
    }
    Reader truncated(data,17);
    if(LanJson::JsonSyntax::validStream(truncated,data.size()+1))return 3;
    std::cout << (expected ? 1 : 0) << '\n';
  }
}
''', encoding='utf-8')
        result = subprocess.run(['g++', '-std=c++11', '-O2', '-Wall', '-Wextra', '-Werror',
                        '-I', str(pathlib.Path(__file__).resolve().parents[1] / 'src'),
                        str(source), '-o', str(cls.executable)], capture_output=True, text=True)
        if result.returncode:
            cls.directory.cleanup()
            raise RuntimeError(result.stderr)

    @classmethod
    def tearDownClass(cls):
        cls.directory.cleanup()

    def check(self, cases):
        result = subprocess.run([str(self.executable)],
                                input=''.join(body.hex() + '\n' for body, _ in cases),
                                capture_output=True, text=True, check=True)
        actual = result.stdout.splitlines()
        self.assertEqual(len(actual), len(cases))
        for (body, expected), value in zip(cases, actual):
            self.assertEqual(value, '1' if expected else '0', repr(body))

    def test_valid_json(self):
        values = [b'{}', b'[]', b' \n {"x":true,"y":null,"n":-1.2e+3} \t',
                  b'[0,-0,1,2.4,1e0,3E-1,{},[],true,false,null]',
                  b'{"x":"\\u0000\\uD83D\\uDE00"}',
                  json.dumps({'message': '中文 😀', 'escapes': '\n\t\r\b\f\\"/'},
                             ensure_ascii=False).encode(), b'{"a":1,"a":2}',
                  b'[' * 12 + b']' * 12]
        self.check([(body, True) for body in values])

    def test_invalid_json_and_utf8(self):
        values = [b'', b'null', b'42', b'"text"', b'{', b'[', b'{}x', b'{}{}',
                  b"{'a':1}", b'{a:1}', b'{true:1}', b'{"a":01}', b'[+1]',
                  b'[1.]', b'[.1]', b'[1e]', b'[--1]', b'[0x1]', b'[NaN]',
                  b'[Infinity]', b'[truefalse]', b'[false null]', b'[1,]', b'{"a":1,}',
                  b'{"a" 1}', b'{/*x*/}', b'{"x":"raw\nnewline"}',
                  b'{"x":"\\x00"}', b'{"x":"\\u001"}',
                  b'{"x":"\xff"}', b'{"x":"\xc0\x80"}',
                  b'{"x":"\xed\xa0\x80"}', b'{"x":"\xf4\x90\x80\x80"}',
                  b'{"x":"\x00"}', b'{}\x00', b'[' * 13 + b']' * 13]
        self.check([(body, False) for body in values])

    def test_generated_documents_and_mutations(self):
        rng = random.Random(20261106)
        def value(depth=0):
            kind = rng.randrange(6 if depth < 4 else 4)
            if kind == 0:
                return None
            if kind == 1:
                return rng.choice([True, False])
            if kind == 2:
                return rng.randrange(-10**15, 10**15) / rng.choice([1, 100, 10000])
            if kind == 3:
                return ''.join(rng.choice('中文😀abc"\\\n\t\x00') for _ in range(rng.randrange(20)))
            if kind == 4:
                return [value(depth + 1) for _ in range(rng.randrange(6))]
            return {str(i): value(depth + 1) for i in range(rng.randrange(6))}
        cases = []
        for _ in range(500):
            doc = {'data': value()}
            body = json.dumps(doc, ensure_ascii=rng.choice([True, False])).encode()
            cases.extend([(body, True), (body + b'garbage', False), (body[:-1], False)])
        self.check(cases)

    def test_random_bytes_agree_with_standard_parser(self):
        rng = random.Random(32)
        cases = []
        alphabet = b'{}[]:,\"\\-+0123456789.eEtruefalsn \t\r\n'
        def reject_constant(_):
            raise ValueError('nonstandard number')
        for _ in range(5000):
            body = bytes(rng.choice(alphabet) for _ in range(rng.randrange(50)))
            try:
                parsed = json.loads(body, parse_constant=reject_constant)
                accepted = isinstance(parsed, (dict, list))
            except (ValueError, UnicodeError):
                accepted = False
            cases.append((body, accepted))
        self.check(cases)

    def test_stream_boundaries_and_large_documents(self):
        cases=[]
        for offset in range(245,260):
            for token in [b'\xe4\xb8\xad',b'\xf0\x9f\x98\x80',b'\\uD83D\\uDE00',b'\\\\\\"']:
                body=b'{"s":"'+b'a'*offset+token+b'"}'
                cases.extend([(body,True),(body[:-2],False)])
        for size in [50000,65536,102400]:
            cases.append((b'{"x":"'+b'a'*(size-8)+b'"}',True))
        self.check(cases)


if __name__ == '__main__':
    unittest.main()
