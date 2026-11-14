import os
from pathlib import Path
import unittest
from build_http_headers import transform


class HeaderBuildTests(unittest.TestCase):
    def test_pinned_parser_adaptation(self):
        core = Path(os.environ.get('PLATFORMIO_CORE_DIR', str(Path.home() / '.platformio')))
        source = core / 'packages/framework-arduinoespressif32/libraries/WebServer/src/Parsing.cpp'
        if not source.is_file():
            self.skipTest('Pinned ESP32 framework not installed')
        raw = source.read_bytes()
        actual = transform(raw, 'cooperative_header.h')
        self.assertEqual(actual.count('if(!headers.line(req))return false;'), 3)
        # The body/multipart parser must be preserved byte for byte.
        marker = 'bool WebServer::_parseForm('
        self.assertEqual(actual[actual.index(marker):], raw.decode()[raw.decode().index(marker):])
        self.assertIn('GNU Lesser General Public', actual)
        with self.assertRaises(RuntimeError):
            transform(raw + b'\n', 'cooperative_header.h')


if __name__ == '__main__':
    unittest.main()
