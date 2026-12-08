"""Create a private firmware configuration without replacing existing values."""
import argparse
from pathlib import Path
import secrets


def create(project):
    project = Path(project).resolve()
    if not (project / 'platformio.ini').is_file() or not (project / 'src').is_dir():
        raise ValueError('Expected a PlatformIO project with src/ and platformio.ini')
    target = project / 'src/secrets.h'
    content = '''#pragma once
// Private local file. Never commit or distribute it or firmware containing it.
// Empty Wi-Fi values enable first-boot hotspot provisioning.
static const char* WIFI_SSID = "";
static const char* WIFI_PASS = "";
static const char* WEB_USER = "admin";
static const char* WEB_PASS = "%s";
static const char* OTA_PASS = "%s";
''' % (secrets.token_urlsafe(24), secrets.token_urlsafe(24))
    # Exclusive creation is also safe if another setup process runs concurrently.
    with target.open('x', encoding='utf8', newline='\n') as file:
        file.write(content)
    try:
        target.chmod(0o600)
    except OSError:
        pass  # Windows ACLs are inherited; no claim of private ACL enforcement.
    return target


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('project', choices=['local', 'local-data', 'data-only'])
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    try:
        create(root / args.project)
    except FileExistsError:
        parser.exit(1, 'Configuration already exists; no file was overwritten.\n')
    print('Created %s/src/secrets.h. Open it locally to view your unique passwords.' % args.project)
    print('No device was connected or changed. Do not publish this file or its build artifacts.')


if __name__ == '__main__':
    main()
