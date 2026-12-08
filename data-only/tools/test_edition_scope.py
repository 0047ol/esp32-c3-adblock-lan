"""Boundaries for the data-only edition, in addition to actual service tests."""
from pathlib import Path
import re
import unittest

ROOT=Path(__file__).resolve().parents[1]

class EditionScopeTests(unittest.TestCase):
    def test_no_dns_server_or_filtering_state(self):
        main=(ROOT/'src/main.cpp').read_text(encoding='utf8')
        self.assertNotRegex(main,r'(?i)DNSServer|dnsSocket|handleDns|dnsForwarder|blocklist|customDom|bannedIP|allowedIP|getClient')
        self.assertNotRegex(main,r'web\.on\("/(?:ban|blocking|pause|resume|blocklist|setupdate|fetchnow|upload)"')
        for name in ('domain_rules.h','dns_protocol.h','dns_forwarder.h','web_controls.h','blocklist_import.h'):
            self.assertFalse((ROOT/'src'/name).exists())
        self.assertIn('LanJson::begin(web,requireAuth,hasReadAccess,fetchJson,jsonProgress)',main)
        self.assertIn('LittleFS.begin(false)',main)
        self.assertIn('ArduinoOTA.handle()',main)

    def test_no_extra_flash_writes_from_metrics(self):
        metrics=(ROOT/'src/hardware_load.h').read_text(encoding='utf8')
        self.assertNotRegex(metrics,r'LittleFS|Preferences|previousQueries|qps')

    def test_embedded_assets_have_no_missing_files(self):
        source=(ROOT/'demo/index.html').read_text(encoding='utf8')
        for name in re.findall(r'(?:src|href)=["\']?([\w.-]+\.(?:js|css))',source):
            self.assertTrue((ROOT/'demo'/name).is_file(),name)

if __name__=='__main__':unittest.main()
