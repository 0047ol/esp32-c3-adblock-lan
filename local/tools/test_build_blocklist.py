import pathlib
import subprocess
import sys
import tempfile
import unittest

from build_blocklist import HASH_BYTES, fnv, norm


class BuildBlocklistTests(unittest.TestCase):
    def test_normalization_preserves_www_and_rejects_urls(self):
        self.assertEqual(norm(' WWW.Example.COM. '), 'www.example.com')
        for value in ['http://example.com', 'foo..com', '*.example.com', 'a*.com', 'a_.com', '-a.com', 'a-.com']:
            self.assertEqual(norm(value), '', value)

    def test_exception_removes_conflicting_parent_and_child_hashes(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            source, output = root / 'rules', root / 'out.bin'
            source.write_text('||example.com^\n@@||ok.example.com^\n||a.ok.example.com^\n||ads.other.com^\n', encoding='utf-8')
            subprocess.run([sys.executable, str(pathlib.Path(__file__).with_name('build_blocklist.py')),
                            str(output), str(source)], check=True, capture_output=True)
            self.assertEqual(output.read_bytes(), fnv(b'ads.other.com').to_bytes(HASH_BYTES, 'little'))

    def test_empty_generation_preserves_existing_output(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            source, output = root / 'rules', root / 'out.bin'
            source.write_text('invalid\n*.unsupported.com\n', encoding='utf-8')
            output.write_bytes(b'original')
            result = subprocess.run([sys.executable, str(pathlib.Path(__file__).with_name('build_blocklist.py')),
                                     str(output), str(source)], capture_output=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(output.read_bytes(), b'original')

    def test_hosts_line_includes_every_domain(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory)
            source = root / 'hosts'
            output = root / 'blocklist.bin'
            source.write_text('0.0.0.0 ads.example.com tracker.example.com # comment\n'
                              '127.0.0.1 metrics.example.com\n', encoding='utf-8')

            subprocess.run([sys.executable, str(pathlib.Path(__file__).with_name('build_blocklist.py')),
                            str(output), str(source)], check=True, capture_output=True, text=True)

            data = output.read_bytes()
            hashes = {int.from_bytes(data[i:i + HASH_BYTES], 'little')
                      for i in range(0, len(data), HASH_BYTES)}
            expected = {fnv(domain.encode()) for domain in
                        ('ads.example.com', 'tracker.example.com', 'metrics.example.com')}
            self.assertEqual(hashes, expected)


if __name__ == '__main__':
    unittest.main()
