"""Guard shared security/scheduling code without adding the JSON service to local."""
from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[1]

class RuntimeParityTests(unittest.TestCase):
    def test_shared_login_and_localization(self):
        for name in ('demo/i18n.js','demo/network.js','demo/login.html','demo/dialogs.css','tools/build_i18n.py'):
            with self.subTest(file=name):
                self.assertEqual((ROOT/'local'/name).read_bytes(),(ROOT/'local-data'/name).read_bytes())

    def test_shared_transport_and_storage_headers(self):
        for name in ('dns_forwarder.h','cooperative_body.h','cooperative_header.h',
                     'cooperative_web.h','cooperative_write.h','bounded_http.h',
                     'network_settings.h','network_web.h','filesystem_space.h','text_storage.h','firmware_image.h','cooperative_file.h'):
            with self.subTest(file=name):
                self.assertEqual((ROOT/'local/src'/name).read_bytes(),(ROOT/'local-data/src'/name).read_bytes())

    def test_management_handlers_and_auth_are_aligned(self):
        local=(ROOT/'local/src/main.cpp').read_text(encoding='utf8')
        data=(ROOT/'local-data/src/main.cpp').read_text(encoding='utf8')
        for start,end in [('static constexpr unsigned WEB_SESSION_COUNT=','static void handleStats()'),
                          ('static const char* CSRF_HEADER','// ---------- validated'),
                          ('static bool isBannedIP','static void loadBanned'),
                          ('static const uint32_t upstreamIPs','static const uint16_t DNS_PORT')]:
            self.assertEqual(local[local.index(start):local.index(end)],data[data.index(start):data.index(end)])
        controls=(ROOT/'local-data/src/web_controls.h').read_text(encoding='utf8').replace('data_fields.h','client_fields.h').replace('DataFields::','ClientFields::')
        self.assertEqual((ROOT/'local/src/web_controls.h').read_text(encoding='utf8'),controls)

    def test_local_remains_pure_dns(self):
        source=(ROOT/'local/src/main.cpp').read_text(encoding='utf8')
        self.assertNotIn('LanJson',source)
        self.assertNotIn('fetchJson',source)
        for name in ('lan_json.h','data_service.h','json_file.h'):
            self.assertFalse((ROOT/'local/src'/name).exists())
        html=(ROOT/'local/demo/index.html').read_text(encoding='utf8')
        self.assertNotIn('id=dataService',html)
        self.assertNotIn('dataset-card.js',html)
        self.assertIn('id=clientWhitelist',html)
        self.assertIn('id=logoutButton',html)

if __name__=='__main__':unittest.main()
