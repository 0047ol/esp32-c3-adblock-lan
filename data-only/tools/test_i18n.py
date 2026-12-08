import importlib.util
import json
from pathlib import Path
import re
import unittest

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('build_i18n',ROOT/'tools/build_i18n.py')
i18n=importlib.util.module_from_spec(spec)
spec.loader.exec_module(i18n)

class LocalizationTests(unittest.TestCase):
    def test_explicit_static_messages_have_english(self):
        catalog=json.loads((ROOT/'demo/translations.json').read_text(encoding='utf8'))
        missing=[]
        for path in (ROOT/'demo').iterdir():
            if path.suffix not in ('.html','.js') or path.name in ('demo-api.js','i18n.js'):continue
            for match in re.finditer(r'tr\(("(?:\\.|[^"\\])*")\)',path.read_text(encoding='utf8')):
                key=json.loads(match[1])
                if key not in catalog:missing.append((path.name,key))
        self.assertEqual(missing,[])

    def test_only_referenced_translations_are_inlined_and_script_is_safe(self):
        catalog=json.loads((ROOT/'demo/translations.json').read_text(encoding='utf8'))
        key=next(key for key in catalog if '<' in key and '"' in key)
        runtime=i18n.render(ROOT/'demo',['tr('+json.dumps(key)+')'])
        encoded=runtime.split('const EN=',1)[1].split(';\n',1)[0]
        selected=json.loads(encoded)
        self.assertEqual(selected[key],catalog[key])
        self.assertLess(len(selected),len(catalog))
        self.assertTrue(all(item in key for item in selected))
        self.assertNotIn('</script',runtime.lower())
        self.assertNotIn('MutationObserver',runtime)
        self.assertIn('[data-i18n-ignore]',runtime)

    def test_generated_setup_and_login_are_self_contained(self):
        portal=(ROOT/'src/portal_i18n.h').read_text(encoding='utf8')
        self.assertIn('Wi-Fi setup',portal)
        self.assertNotIn('<script src=',portal)
        source=(ROOT/'src/main.cpp').read_text(encoding='utf8')
        self.assertIn('<b data-i18n-ignore>',source)
        login=ROOT/'src/login_page.h'
        if login.exists():
            page=login.read_text(encoding='utf8')
            self.assertIn('Enter the admin password',page)
            self.assertIn('button[type="submit"]',page)
            self.assertNotIn('<script src=',page)

if __name__=='__main__':unittest.main()
