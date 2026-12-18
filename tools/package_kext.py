"""Build and archive the unsigned reference kext with its license notice."""
from hashlib import sha256
from io import BytesIO
from pathlib import Path
import subprocess
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

from prepare import BUNDLE, metadata, require


def build():
    log = subprocess.check_output(['./tools/build.sh', '--bundle'], text=True)
    dest = Path(log.splitlines()[-1].removeprefix('Unsigned research bundle in '))
    require(dest.parent == Path('build') and dest.name.startswith('bundle.'), 'Unexpected build path')
    contents = dest / 'ASM4242CM.kext/Contents'
    binary = contents / 'MacOS/ASM4242CM'
    header = subprocess.check_output(['otool', '-hv', binary], text=True)
    require('KEXTBUNDLE' in header and
            subprocess.check_output(['lipo', '-archs', binary], text=True).strip() == 'x86_64',
            'Expected an x86_64 kext')
    require('LC_CODE_SIGNATURE' not in subprocess.check_output(['otool', '-l', binary], text=True),
            'Unexpected signature')
    return (contents / 'Info.plist').read_bytes(), binary.read_bytes()


def check(info, binary, version):
    require(info == Path('src/Info.plist').read_bytes() and BUNDLE.encode()+b'\0' in binary
            and version.encode()+b'\0' in binary, 'Unexpected metadata')
    forbidden = [b'/users/', b'github', b'.local.json', b'profile085.inc']
    require(not any(s in info.lower() or s in binary.lower() or s in binary for s in forbidden),
            'Review package for private data or legacy metadata')


def archive(info, binary, license_text):
    data = BytesIO()
    with ZipFile(data, 'w') as bundle:
        files = [
            ('ASM4242CM.kext/Contents/Info.plist', info, 0o644),
            ('ASM4242CM.kext/Contents/MacOS/ASM4242CM', binary, 0o755),
            ('ASM4242CM.kext/Contents/Resources/LICENSE', license_text, 0o644),
            ('LICENSE', license_text, 0o644),
        ]
        for name, payload, mode in files:
            entry = ZipInfo(name)
            entry.create_system = 3
            entry.external_attr = (0o100000 | mode) << 16
            bundle.writestr(entry, payload, compress_type=ZIP_DEFLATED, compresslevel=9)
    return data.getvalue()


if __name__ == '__main__':
    version = metadata()
    subprocess.run(['python3', '-B', 'tools/test_identity.py'], check=True)
    info, binary = build()
    check(info, binary, version)
    require((info, binary) == build(), 'Independent builds differ')
    license_text = Path('LICENSE').read_bytes()
    require(b'MIT License' in license_text and b'zzzyy678' in license_text,
            'Missing MIT license notice')
    package = archive(info, binary, license_text)
    with ZipFile(BytesIO(package)) as bundle:
        require(bundle.read('LICENSE') == license_text and
                bundle.read('ASM4242CM.kext/Contents/Resources/LICENSE') == license_text,
                'License notice missing from archive')
    target = Path('dist', f'ASM4242CM-{version}-x86_64.zip')
    target.parent.mkdir(exist_ok=True)
    digest = sha256(package).hexdigest()+'  '+target.name+'\n'
    for path, data in [(target, package), (target.with_suffix('.zip.sha256'), digest.encode())]:
        if path.exists():
            require(path.read_bytes() == data, 'Existing file differs: '+str(path))
        else:
            with path.open('xb') as stream:
                stream.write(data)
    print(digest, end='')
