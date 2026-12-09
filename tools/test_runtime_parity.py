"""Guard shared security/scheduling code without adding the JSON service to local."""
from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[1]

class RuntimeParityTests(unittest.TestCase):
    def test_data_only_retains_shared_service_security_and_transport(self):
        data=ROOT/'local-data'
        standalone=ROOT/'data-only'
        for name in ('src/data_service.cpp','src/data_fields.h','src/doctor_report.h','src/reply_streams.h',
                     'src/json_file.h','src/json_syntax.h','src/json_response.h',
                     'src/bounded_http.h','src/cooperative_body.h','src/cooperative_file.h',
                     'src/cooperative_header.h','src/pending_clients.h','src/cooperative_web.h','src/cooperative_write.h',
                     'src/filesystem_space.h','src/text_storage.h','src/firmware_image.h','src/network_web.h',
                     'demo/dataset-card.js','demo/session.js','demo/network.js','demo/dialogs.js'):
            with self.subTest(file=name):
                expected=(data/name).read_text(encoding='utf8')
                actual=(standalone/name).read_text(encoding='utf8')
                # Only the standalone edition has the larger per-file limit.
                # Error messages must report its actual capacity as well.
                if name=='src/data_service.cpp':
                    actual=actual.replace('256 KiB','100 KiB').replace('262144','102400')
                if name=='src/filesystem_space.h':
                    # Both editions use the same live allocation query and staging floor.
                    # The standalone edition reserves additional blocks at commit.
                    self.assertEqual(expected[expected.index('inline bool info'):expected.index('// These editions')],
                                     actual[actual.index('inline bool info'):actual.index('// One incoming POST')])
                    self.assertIn('2 * LanJson::MAX_BYTES + 32 * 1024',actual)
                    self.assertIn('inline bool canReplace(const String&,size_t){return true;}',expected)
                    expected=expected[expected.index('inline bool available'):]
                    actual=actual[actual.index('inline bool available'):]
                self.assertEqual(expected,actual)
        baseline=(data/'src/main.cpp').read_text(encoding='utf8')
        main=(standalone/'src/main.cpp').read_text(encoding='utf8')
        for start,end in [('static constexpr unsigned WEB_SESSION_COUNT=','static void handleStats()'),
                          ('// Management writes require','// ---------- validated')]:
            expected=baseline[baseline.index(start):baseline.index(end)]
            if start.startswith('// Management'):
                actual=main[main.index(start):main.index('static void yieldIdle()')]
                self.assertEqual(expected.strip(),actual.strip())
            else:
                self.assertEqual(expected,main[main.index(start):main.index(end)])

    def test_shared_login_and_localization(self):
        for name in ('demo/i18n.js','demo/network.js','demo/login.html','demo/dialogs.css','tools/build_i18n.py'):
            with self.subTest(file=name):
                self.assertEqual((ROOT/'local'/name).read_bytes(),(ROOT/'local-data'/name).read_bytes())

    def test_shared_transport_and_storage_headers(self):
        for name in ('dns_forwarder.h','cooperative_body.h','cooperative_header.h',
                     'cooperative_web.h','pending_clients.h','cooperative_write.h','bounded_http.h',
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
