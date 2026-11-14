import gzip
from pathlib import Path
import re
import tempfile
import unittest

from check_public_tree import check, content_issues
from setup_secrets import create


class ConfigurationTests(unittest.TestCase):
    def test_unique_passwords_no_overwrite(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / 'src').mkdir()
            (root / 'platformio.ini').touch()
            target = create(root)
            before = target.read_bytes()
            passwords = re.findall(r'(?:WEB|OTA)_PASS = "([^"]+)"', before.decode())
            self.assertEqual(len(passwords), 2)
            self.assertTrue(all(len(value) >= 32 for value in passwords))
            self.assertNotEqual(*passwords)
            with self.assertRaises(FileExistsError):
                create(root)
            self.assertEqual(target.read_bytes(), before)
            target.unlink()
            create(root)
            self.assertNotEqual(target.read_bytes(), before)

    def test_wrong_directory_rejected(self):
        with tempfile.TemporaryDirectory() as folder:
            with self.assertRaises(ValueError):
                create(folder)


class PublicationTests(unittest.TestCase):
    def test_private_files_and_packed_page_checked(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / 'src').mkdir()
            (root / 'src/secrets.h').write_text('private fixture')
            packed = gzip.compress(b'private-fixture-value')
            (root / 'src/page.h').write_text('const int PAGE_GZ[]={' + ','.join(map(str, packed)) + '};')
            findings = check(root, ['private-fixture-value'])
            self.assertTrue(any(category == 'private-or-unexpected-file' for _, _, category in findings))
            self.assertTrue(any(':decompressed' in path for path, _, _ in findings))
            self.assertTrue(all('private-fixture-value' not in str(entry) for entry in findings))

    def test_public_dns_documentation_and_synthetic_identifiers_allowed(self):
        self.assertEqual(content_issues('223.5.5.5 192.0.2.10 198.51.100.20 203.0.113.7 192.168.4.1 02:00:00:00:00:18'), [])

    def test_only_reviewed_screenshot_location_allows_png(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / 'docs/images').mkdir(parents=True)
            png = b'\x89PNG\r\n\x1a\n' + b'synthetic-format-fixture'
            (root / 'docs/images/demo.png').write_bytes(png)
            self.assertEqual(check(root), [])
            (root / 'elsewhere.png').write_bytes(png)
            self.assertTrue(any(path == 'elsewhere.png' for path, _, _ in check(root)))
            (root / 'docs/images/demo.png').write_bytes(b'invalid')
            self.assertTrue(any(category == 'invalid-screenshot' for _, _, category in check(root)))

    def test_private_needle_detected_without_echo(self):
        findings = content_issues('token: private-fixture', ['private-fixture'])
        self.assertEqual(findings, [(1, 'private-value')])

    def test_address_after_escaped_newline_is_not_missed(self):
        address = '.'.join(map(str, [192, 168, 123, 45]))
        self.assertEqual(content_issues('"first\\n' + address + '"'), [(1, 'non-example-address')])


if __name__ == '__main__':
    unittest.main()
