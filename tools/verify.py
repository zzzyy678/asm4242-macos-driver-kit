"""Check the tracked source set, its digests and relative documentation links."""
from pathlib import Path
import hashlib, re, subprocess, sys

manifest=Path('MANIFEST.sha256')
def stop(msg):
    raise SystemExit(msg)

if Path('.git').exists():
    names=subprocess.check_output(['git','ls-files','-z']).decode().strip('\0').split('\0')
else:
    names=[str(p) for p in Path('.').rglob('*') if p.is_file() and
           p.parts[0] not in {'build','dist','local'} and p.name!='.DS_Store']
paths=set(names)-{str(manifest)}
if not {'VERSION','LICENSE','src/Info.plist','README.md','tests/test_dual078.inc','tests/test_link080.inc','src/Link080.inc',
        'src/Identity085.hpp','tools/package_kext.py','tools/test_identity.py','tests/test_identity085.cpp',
        'docs/assets/asm4242.svg','docs/COMPATIBILITY.md','tools/snapshot.sh','README.en.md',
        'docs/OPENCORE.md','tools/opencore.py','tools/oc_add.py','tools/test_usb_map.py',
        'tools/startup_status.py','tests/test_startup_status.py','src/Storage047.inc',
        'tools/capture_board.py','tests/test_capture_board.py',
        'profiles/X870-I.json','tools/board_profile.py','tools/topology.py',
        'tests/test_topology.py','tests/registry049.py','tests/test_other049.cpp',
        'tools/dual_status.py','src/Flows047.hpp','tests/test_pair047.inc','tests/test_multiip047.inc',
        'tests/test_opencore.py','tests/test_oc_add.py'}<=paths:
    stop('Incomplete checkout')
lines=[]
for name in sorted(paths):
    path=Path(name)
    if path.is_symlink() or not path.is_file():
        stop('Invalid source path '+name)
    if path.parts[0] in {'local','build','dist','EFI','runs'} or path.name in {
            'config.plist','Profile085.inc','.env','.DS_Store'} or name.endswith((
            '.local.json','.log','.panic','.ips','.ioreg','.kc','.zip','.tar.gz','.dmp')):
        stop('Private file '+name)
    data=path.read_bytes()
    text=data.decode('utf-8')
    if re.search(r'/Users[/]|fe80[:][:]|192[.]168[.]|BEGIN [A-Z ]*PRIVATE KEY|gh[pousr]_[A-Za-z0-9]{20,}|github_pat_[A-Za-z0-9_]{30,}',text):
        stop('Check for sensitive data in '+name)
    if re.search(r'(?i)\b(?:0x)?174c(?!00000000000[12])[0-9a-f]{12}',text):
        stop('Review non-fixture hardware UID in '+name)
    if path.suffix=='.plist' and 'github' in text.lower():
        stop('Unexpected bundle namespace in '+name)
    if path.suffix=='.md':
        for link in re.findall(r'\]\(([^)]+)\)',text):
            if link.startswith(('https://','#')):continue
            target=(path.parent/link.split('#')[0]).resolve()
            if Path.cwd() not in target.parents or not target.exists():stop('Invalid link '+name+' '+link)
    lines.append(hashlib.sha256(data).hexdigest()+'  '+name+'\n')
expected=''.join(lines)
if sys.argv[1:]==['--write']:
    manifest.write_text(expected)
elif sys.argv[1:] or manifest.read_text()!=expected:
    stop('Manifest mismatch')
print('Verified',len(lines),'source files')
