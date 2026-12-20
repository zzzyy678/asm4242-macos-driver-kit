"""Update only Kernel/Add in a parsed OpenCore configuration. No filesystem access."""
import unicodedata

DRIVER = 'ASM4242CM.kext'
LEGACY_MAP = 'USBMap-UXHC.kext'
LEGACY_PROBE = 'ASM4242Probe.kext'
LEGACY_XHCI = 'ASM4242XHCIGeneric.kext'
BINARY = 'Contents/MacOS/ASM4242CM'
PLIST = 'Contents/Info.plist'
# OpenCore uses Darwin versions. macOS Tahoe 26.x runs Darwin 25.x.
MIN_KERNEL = '25.0.0'
MAX_KERNEL = '25.99.99'
EXECUTABLES = {
    DRIVER: BINARY,
    LEGACY_MAP: '',
    LEGACY_PROBE: 'Contents/MacOS/ASM4242Probe',
    LEGACY_XHCI: '',
}


def _resembles_target(path):
    # Treat case variants, nested copies and renamed builds as ambiguous.
    folded = unicodedata.normalize('NFKC', path).casefold()
    key = ''.join(c for c in folded if c.isalnum())
    return any(name in key for name in ('asm4242', 'usbmapuxhc', 'uxhcusbmap'))


def apply(config):
    """Add or update the reference driver in place. Reject ambiguity before edits."""
    kernel = config.get('Kernel') if isinstance(config, dict) else None
    entries = kernel.get('Add') if isinstance(kernel, dict) else None
    if not isinstance(entries, list):
        raise ValueError('Expected Kernel/Add array')

    found = {}
    for item in entries:
        if not isinstance(item, dict):
            raise ValueError('Invalid Kernel/Add entry')
        path = item.get('BundlePath')
        if not isinstance(path, str) or not path.strip():
            raise ValueError('Invalid Kernel/Add bundle path')
        if any(not isinstance(item.get(k, ''), str) for k in ('ExecutablePath', 'PlistPath')):
            raise ValueError('Invalid Kernel/Add path type')
        if path not in EXECUTABLES:
            if any(_resembles_target(item.get(k, '')) for k in
                   ('BundlePath', 'ExecutablePath', 'PlistPath')):
                raise ValueError('Ambiguous ASM4242 driver or USB map')
            continue
        if path in found:
            raise ValueError('Duplicate ASM4242 driver or USB map')
        if item.get('ExecutablePath') != EXECUTABLES[path] or item.get('PlistPath') != PLIST:
            raise ValueError('Unexpected ASM4242 bundle layout')
        if type(item.get('Enabled')) is not bool or any(
                not isinstance(item.get(k, ''), str)
                for k in ('Arch', 'Comment', 'MinKernel', 'MaxKernel')):
            raise ValueError('Invalid ASM4242 entry type')
        if path in (LEGACY_PROBE, LEGACY_XHCI) and item.get('Arch') not in ('Any', 'x86_64'):
            raise ValueError('Unexpected legacy ASM4242 architecture')
        if path == LEGACY_PROBE and item['Enabled']:
            raise ValueError('Active ASM4242 probe conflicts with driver')
        found[path] = item

    new = dict(Arch='x86_64', BundlePath=DRIVER, Comment='ASM4242CM',
               Enabled=True, ExecutablePath=BINARY, MaxKernel=MAX_KERNEL,
               MinKernel=MIN_KERNEL, PlistPath=PLIST)
    if DRIVER in found:
        new['Comment'] = found[DRIVER].get('Comment', new['Comment'])
        found[DRIVER].update(new)
    else:
        entries.append(new)
    for path in (LEGACY_MAP, LEGACY_XHCI):
        if path in found:
            found[path]['Enabled'] = False
