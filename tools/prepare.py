"""Materialize source in a disposable directory, without editing the checkout."""
from copy import deepcopy
from pathlib import Path
import plistlib, shutil, struct, sys
from board_profile import REFERENCE, render

def require(ok, message):
    if not ok:
        raise SystemExit(message)

BUNDLE='dev.zzzyy678.ASM4242CM'

def assemble():
    require(not Path('src/Profile085.inc').exists(), 'Unexpected generated profile in source')
    info=plistlib.loads(Path('src/Info.plist').read_bytes())
    version=Path('VERSION').read_text().strip()
    require(info['CFBundleVersion']==info['CFBundleShortVersionString']==version and
            f'"{version}"' in Path('src/info.c').read_text(), 'Version mismatch')
    require(info['CFBundleIdentifier']==BUNDLE and info['CFBundleExecutable']=='ASM4242CM'
            and info['CFBundlePackageType']=='KEXT' and
            f'KMOD_EXPLICIT_DECL({BUNDLE}, "{version}",' in Path('src/info.c').read_text(),
            'Bundle identity mismatch')
    drivers=info['IOKitPersonalities']
    apple={
        'ASM4242NativeASMedia':'com.apple.driver.usb.AppleUSBXHCIPCI',
    }
    own={'ASM4242InterruptPolicy','ASM4242NativePrep','ASM4242PCIHoldDown',
         'ASM4242PCIHoldUp','ASM4242PollControl','ASM4242PollHAL'}
    require(set(drivers)==own | set(apple), 'Unexpected driver set')
    for name, driver in drivers.items():
        require(driver['CFBundleIdentifier']==apple.get(name,BUNDLE), 'Unexpected owner for '+name)
    # Validate the generated wiring against the independent, previously tested
    # map before applying the narrower PCI match to the packaged copy.
    reference=Path('profiles/USBMap-UXHC.kext/Contents/Info.plist')
    maps=plistlib.loads(reference.read_bytes())['IOKitPersonalities']
    uxhc=deepcopy(REFERENCE.usb)
    require(uxhc is not None, 'Missing reviewed USB wiring')
    name=uxhc['model']+'-UXHC'
    require(plistlib.dumps(maps)==plistlib.dumps({name:uxhc}),
            'Embedded USB map differs from reference')
    target={'pcidebug':REFERENCE.endpoints[0], 'assigned-addresses':struct.pack('<5I',*REFERENCE.bars[0])}
    for driver in ('ASM4242InterruptPolicy','ASM4242NativeASMedia'):
        item=drivers[driver]
        require(item.get('IOProviderClass')=='IOPCIDevice' and item.get('IOPCIPrimaryMatch')=='0x24261b21'
                and 'IOPropertyMatch' not in item and 'IOParentMatch' not in item,
                'Unexpected USB controller match')
        item['IOPropertyMatch']=target.copy()
    uxhc['IOParentMatch']['IOPropertyMatch'].update(target)
    drivers[name]=uxhc
    hal=drivers['ASM4242PollHAL']
    require(hal['linkDetails']==bytes.fromhex('0000000002000000') and
            hal['ASMAutoDual078'] is True and hal['ASMLink080'] is True, 'Unexpected HAL profile')
    return info

def metadata():
    return assemble()['CFBundleVersion']

def bundle_info():
    return plistlib.dumps(assemble(),sort_keys=False)

def main():
    out=Path(sys.argv[1])
    require(sys.argv[2:] in ([], ['--mock']), 'No private profile required')
    info=bundle_info()
    require(not Path('src/Board049.hpp').exists(), 'Unexpected generated board in source')
    shutil.copytree('src',out/'src')
    (out/'src/Info.plist').write_bytes(info)
    (out/'src/Board049.hpp').write_text(render(REFERENCE))
    if sys.argv[2:]:
        prepare_mocks(out)

def prepare_mocks(out):
    # Build host mocks against the same implementation as the kernel build.
    for name,mark,dst in [('NativePrep039.cpp','class ASM4242NativePrep :','early038.inc'),
                          ('PollHAL039.cpp','namespace Poll029 {','assembled038.inc')]:
        s=(out/'src'/name).read_text()
        (out/dst).write_text(s[s.index(mark):])

    # Only the disposable mock translation unit grants tests080 access to
    # the sampled registers and the session close path. Keep src pristine.
    for path, marker in [(out/'assembled038.inc', 'Session078 dual078{};'),
                         (out/'src'/'Link080.inc', 'struct Sample080 {')]:
        source=path.read_text()
        require(source.count(marker)==1, 'Unexpected mock layout')
        path.write_text(source.replace(marker, 'friend void tests080(); '+marker))
if __name__=='__main__':
    main()
