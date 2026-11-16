"""Check a source publication tree; report locations/categories, never values.

This conservative check complements review. It cannot identify every business
secret. Run before creating local secrets, caches or firmware outputs.
"""
import argparse
import gzip
import ipaddress
from pathlib import Path
import re

IPV4 = re.compile(r'(?<![\d.])(?:\d{1,3}\.){3}\d{1,3}(?![\d.])')
MAC = re.compile(r'\b(?:[0-9a-fA-F]{2}:){5}[0-9a-fA-F]{2}\b')
PUBLIC_DNS = {'223.5.5.5', '223.6.6.6', '119.29.29.29', '114.114.114.114',
              '114.114.115.115', '1.1.1.1', '1.0.0.1', '8.8.8.8', '8.8.4.4', '9.9.9.9'}
ALLOWED_IPS = PUBLIC_DNS | {'0.0.0.0', '255.255.255.255', '192.168.4.1'}
DOCUMENTATION = [ipaddress.ip_network(value) for value in
                 ('192.0.2.0/24', '198.51.100.0/24', '203.0.113.0/24', '127.0.0.0/8')]
ALLOWED_EXTENSIONS = {'.md', '.py', '.h', '.cpp', '.js', '.mjs', '.css', '.html',
                      '.ini', '.csv', '.json', '.txt', '.yml', '.yaml'}
DENIED_PARTS = {'backups', 'records', 'evidence', 'data', '.pio', '__pycache__', '.venv', 'node_modules'}
DENIED_EXTENSIONS = {'.bin', '.elf', '.map', '.zip', '.log', '.csv', '.db', '.sqlite', '.sql', '.pem', '.key', '.pfx', '.pyc'}


def content_issues(text, needles=()):
    results = []
    for number, line in enumerate(text.splitlines(), 1):
        categories = set()
        if any(needle and needle in line for needle in needles):
            categories.add('private-value')
        if re.search(r'-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----', line):
            categories.add('private-key')
        if re.search(r'(?i)(?:[a-z]:[\\/](?:Users|web_server|win_shares|Desktop)[\\/]|/home/[^ /]+/)', line):
            categories.add('personal-path')
        if re.search(r'(?i)(?:https?|ftp|postgres(?:ql)?|mysql|mongodb)://[^\s/"<>]+:[^\s/@"<>]+@', line):
            categories.add('url-credentials')
        for token in IPV4.findall(line):
            try:
                address = ipaddress.ip_address(token)
            except ValueError:
                continue
            # Dotted subnet masks are network parameters, not deployment IPs.
            if token.startswith('255.'):
                try:
                    ipaddress.IPv4Network('0.0.0.0/'+token)
                    continue
                except ValueError:
                    pass
            if token not in ALLOWED_IPS and not any(address in network for network in DOCUMENTATION):
                categories.add('non-example-address')
        for token in MAC.findall(line):
            if token.lower() != '00:00:00:00:00:00' and not token.lower().startswith('02:00:00:'):
                categories.add('device-identifier')
        if categories:
            results.append((number, ','.join(sorted(categories))))
    return results


def check(root, needles=()):
    root = Path(root).resolve()
    results = []
    for path in sorted(root.rglob('*')):
        relative = path.relative_to(root)
        if '.git' in relative.parts:
            continue
        if path.is_symlink():
            results.append((relative.as_posix(), 0, 'symlink'))
            continue
        if not path.is_file():
            continue
        if relative.parent.as_posix() == 'docs/images' and path.suffix.lower() == '.png':
            raw = path.read_bytes()
            if not raw.startswith(b'\x89PNG\r\n\x1a\n') or len(raw) > 2_000_000:
                results.append((relative.as_posix(), 0, 'invalid-screenshot'))
            continue
        name = path.name.lower()
        suffix = path.suffix.lower()
        if (set(relative.parts) & DENIED_PARTS or name == 'secrets.h' or name.startswith('.env')
                or name.endswith('.override.ini')
                or (suffix in DENIED_EXTENSIONS and name != 'partitions.csv')
                or (suffix not in ALLOWED_EXTENSIONS and name not in {'license', '.gitignore'})):
            results.append((relative.as_posix(), 0, 'private-or-unexpected-file'))
            continue
        try:
            text = path.read_text(encoding='utf-8-sig')
        except (OSError, UnicodeError):
            results.append((relative.as_posix(), 0, 'non-text-file'))
            continue
        for number, category in content_issues(text, needles):
            results.append((relative.as_posix(), number, category))
        if name == 'page.h':
            try:
                body = text.split('{', 1)[1].rsplit('}', 1)[0]
                packed = bytes(map(int, re.findall(r'\d+', body)))
                html = gzip.decompress(packed).decode('utf8')
                for number, category in content_issues(html, needles):
                    results.append((relative.as_posix() + ':decompressed', number, category))
            except (ValueError, IndexError, OSError, UnicodeError, EOFError):
                results.append((relative.as_posix(), 0, 'invalid-generated-page'))
    return results


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root', type=Path)
    args = parser.parse_args()
    if not args.root.is_dir():
        parser.error('Source directory does not exist')
    results = check(args.root)
    for path, number, category in results:
        print('%s:%s: %s' % (path, number, category))
    print('Public source check: %s (%d findings)' % ('FAIL' if results else 'PASS', len(results)))
    return bool(results)


if __name__ == '__main__':
    raise SystemExit(main())
