"""Prepare or sign the existing updater payload on the owner's offline machine."""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess

HERE = Path(__file__).resolve().parent
parser = argparse.ArgumentParser()
parser.add_argument('zip', type=Path)
parser.add_argument('--sign', type=Path, metavar='EXTERNAL_RSA_KEY')
args = parser.parse_args()
archive = args.zip.resolve(strict=True)
version = re.search(r'#define CLIENT_RELEASE_VERSION "([^"]+)"',
                    (HERE.parents[1] / 'src/game/version.h').read_text())[1]
if archive.name != f'EroClient-{version}-windows-x64.zip':
    parser.error('Unexpected package name or version')
with archive.open('rb') as f:
    digest = hashlib.file_digest(f, 'sha256').hexdigest()
payload = f'amx655/EroClient-Public\nv{version}\n{archive.name}\n{digest}\n'.encode('ascii')
manifest = archive.with_name('update-manifest.txt')
signature = archive.with_suffix('.zip.sig')
if manifest.exists() and manifest.read_bytes() != payload:
    parser.error('Conflicting manifest. Use a fresh staging directory.')
if signature.exists():
    parser.error('Existing signature. Use a fresh staging directory.')
manifest.write_bytes(payload)
if args.sign:
    pin = re.search(r'const publicKey = `(-----BEGIN PUBLIC KEY-----.*?-----END PUBLIC KEY-----\s*)`',
                    (HERE / 'release.go').read_text(), re.S)
    if not pin:
        parser.error('No pinned public key. Installation remains disabled.')
    key = args.sign.resolve(strict=True)
    if key.is_relative_to(HERE.parents[1]) or key.is_relative_to(archive.parent):
        parser.error('Keep the private key outside the repository and release directory')
    public = archive.with_name('release-public.pem')
    public.write_bytes(pin[1].encode('ascii'))
    data = subprocess.check_output(['openssl', 'dgst', '-sha256', '-sign', key, manifest])
    if len(data) < 384:
        parser.error('Expected RSA 3072 or larger')
    temp = signature.with_suffix('.sig.partial')
    with temp.open('xb') as f:
        f.write(data)
    try:
        subprocess.run(['openssl', 'dgst', '-sha256', '-verify', public,
                        '-signature', temp, manifest], check=True)
        temp.rename(signature)
    finally:
        temp.unlink(missing_ok=True)
