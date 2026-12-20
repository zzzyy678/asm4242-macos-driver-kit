"""Prepare a new offline OpenCore plist for the X870-I reference layout only."""
import argparse
from copy import deepcopy
from hashlib import sha256
import json
import mmap
import os
from pathlib import Path
import plistlib
import re
import sys

import oc_add
import topology
from board_profile import REFERENCE

HOST = REFERENCE.path
TAG = REFERENCE.marker
OWNER = 'com.apple.iokit.IOPCIFamily'
SYMBOL = '__ZN17IOPCIConfigurator17bridgeFinishProbeEP16IOPCIConfigEntry'
LENGTH = 79985
SECTIONS_SIZE = 310860
SECTIONS_SHA = '381a175e9a19178917d18a4be1e53fdb5de7f524c8fdc521f76034815b14551a'
LEGACY_RULE_SHA = 'f5bced51cb94cac953b508eeb6dc875bee6151e840c8ed5f2c1c1d58c23c4868'
RULE_SHA = '7c61b1d21764723e09ab575477f3aca260d9eea25dc71abea291b9a0e62fc42d'
LIMIT = 512 * 1024


def require(ok, message):
    if not ok:
        raise ValueError(message)


class UniqueDict(dict):
    def __setitem__(self, key, value):
        require(key not in self, 'Duplicate plist key')
        super().__setitem__(key, value)


def parse(raw):
    require(len(raw) < LIMIT, 'Configuration exceeds the tested 512 KiB limit')
    try:
        # Reject duplicate keys during decoding only. Updating a validated
        # existing Enabled key in a migration is a legitimate assignment.
        plistlib.loads(raw, fmt=plistlib.FMT_XML, dict_type=UniqueDict)
        return plistlib.loads(raw, fmt=plistlib.FMT_XML)
    except Exception:
        raise ValueError('Expected a valid XML plist with unique keys') from None


def fingerprint(rule):
    require(all(isinstance(rule.get(key), bytes) and len(rule[key]) == LENGTH
                for key in ('Find', 'Mask', 'Replace', 'ReplaceMask')), 'Malformed PCI rule data')
    values = {k: (v.hex() if isinstance(v, bytes) else v)
              for k, v in rule.items() if k != 'Comment'}
    return sha256(json.dumps(values, sort_keys=True, separators=(',', ':')).encode()).hexdigest()


def read_sections(image):
    # 25G241 x86_64 IOPCIFamily 2.9. The two contiguous text and constant
    # sections must match in full. No Apple bytes are shipped with the tool.
    key = b'PCI-Thunderbolt\0'
    pos = 0
    result = None
    while True:
        pos = image.find(key, pos)
        if pos < 0:
            break
        start = pos - 280495
        pos += len(key)
        if start < 0 or start + SECTIONS_SIZE > len(image):
            continue
        data = image[start:start+SECTIONS_SIZE]
        if sha256(data).hexdigest() == SECTIONS_SHA:
            require(result is None, 'Multiple matching PCI components')
            result = data
    require(result is not None, 'Missing exact x86_64 IOPCIFamily sections matching the reviewed layout')
    return result


def rule_from_image(image):
    sections = read_sections(image)
    # Preserve the original single, coupled OpenCore match. Refuse a partial
    # match even if the four edited fields happen to have the expected values.
    source = sections[200526:200526+LENGTH]
    find, mask, replace, bits = (bytearray(LENGTH) for _ in range(4))
    for start, size in ((0, 2436), (30414, 16), (31633, 29), (31674, 44),
                        (32306, 76), (79968, 17)):
        find[start:start+size] = source[start:start+size]
        mask[start:start+size] = b'\xff' * size
    for start, value in ((113, bytes.fromhex('4180bf52010000000f84e80400000f1f00')),
                         (2273, b'\x03'), (32326, (16 << 20).to_bytes(4, 'little')),
                         (79969, TAG.encode())):
        replace[start:start+len(value)] = value
        bits[start:start+len(value)] = b'\xff' * len(value)
    rule = dict(Arch='x86_64', Base=SYMBOL,
                Comment='ASM4242 U4UP slot roles and 16 MiB root request',
                Count=1, Enabled=True, Find=bytes(find), Identifier=OWNER, Limit=LENGTH,
                Mask=bytes(mask), MaxKernel=oc_add.MAX_KERNEL, MinKernel=oc_add.MIN_KERNEL,
                Replace=bytes(replace), ReplaceMask=bytes(bits), Skip=0)
    require(fingerprint(rule) == RULE_SHA, 'Unexpected PCI rule fingerprint')
    return rule


def check_marker(properties, host, audit=False):
    added = properties['Add']
    require(isinstance(added, dict) and isinstance(properties['Delete'], dict), 'Invalid OpenCore sections')
    require(not properties['Delete'], 'Review DeviceProperties/Delete manually')
    marker = False
    seen = False
    for path, props in added.items():
        require(isinstance(props, dict), 'Invalid device properties')
        # Avoid injecting a second entry under a spelling variant of the path.
        normalized = re.sub(r'(?<=[(,])(0x[a-f0-9]{1,8}|[0-9]{1,10})(?=[,)])',
                            lambda m: hex(int(m[1], 16 if m[1].startswith('0x') else 10)),
                            ''.join(path.lower().split()))
        same = normalized == host.lower() if audit else path == host
        if normalized.startswith(host.lower()):
            require(same and not seen and set(props) <= {TAG}, 'Conflicting upstream properties')
            seen = True
        for key, value in props.items():
            require(key.lower() not in ('pci-thunderbolt', 'asm4242-port016'),
                    'Conflicting PCI property')
            if key.lower() == TAG.lower():
                require(key == TAG and same and value == b'\x01',
                        'Unexpected upstream marker or path')
                marker = True
    return marker


def paired(properties, patches, host=HOST):
    """Return the verified rule, or None when neither half is present."""
    marker = check_marker(properties, host)
    require(isinstance(patches, list), 'Invalid Kernel/Patch')
    matched = None
    for rule in patches:
        require(isinstance(rule, dict), 'Malformed Kernel/Patch entry')
        require(isinstance(rule.get('Replace', b''), bytes), 'Invalid Kernel/Patch replacement')
        if (rule.get('Base') == SYMBOL or 'asm4242' in str(rule.get('Comment', '')).lower()
                or any(k in rule.get('Replace', b'') for k in (TAG.encode(), b'ASM4242-Port016'))):
            require(matched is None and isinstance(rule.get('Comment'), str)
                    and fingerprint(rule) in (RULE_SHA, LEGACY_RULE_SHA),
                    'Duplicate, altered or conflicting PCI rule')
            matched = rule
    require((matched is not None) == marker, 'U4UP marker and PCI rule must occur together')
    return matched


def prepare(config, image=None, registry=None):
    """Return a modified copy. Refuse to repair ambiguous partial configurations."""
    host = REFERENCE.path
    if registry is not None:
        report = topology.inspect(registry)
        require(not report['differences'], 'Registry differs from the reviewed profile. Run topology.py')
        host = report['opencore_path']
    require(isinstance(config, dict), 'Expected OpenCore configuration')
    out = deepcopy(config)
    require(out['Misc']['Security']['Vault'] == 'Optional',
            'This tool does not manage vaulted configurations')
    require(out['PlatformInfo']['Automatic'] is True and
            out['PlatformInfo']['Generic']['SystemProductName'] == REFERENCE.usb['model'],
            'Only the automatic MacPro7,1 reference profile is supported')
    properties, patches = out['DeviceProperties'], out['Kernel']['Patch']
    existing = paired(properties, patches, host)
    if existing is None:
        require(image is not None, 'Supply --collection from the target x86_64 macOS 26 system')
        properties['Add'].setdefault(host, {})[TAG] = b'\x01'
        patches.append(rule_from_image(image))
    else:
        if image is not None:
            rule_from_image(image)
        # The old digest covers the complete rule including both version bounds.
        # Only update the copy after authentication. Keep its comment and data.
        existing.update(MinKernel=oc_add.MIN_KERNEL, MaxKernel=oc_add.MAX_KERNEL)
    oc_add.apply(out)
    final = paired(properties, patches, host)
    require(final is not None and fingerprint(final) == RULE_SHA, 'Incomplete PCI allocation settings')
    return out


def encode(config):
    # Wrapping large base64 values can exceed the tested size limit.
    raw = plistlib.dumps(config, sort_keys=False)
    raw = re.sub(rb'<data>([^<]*)</data>',
                 lambda m: b'<data>'+b''.join(m[1].split())+b'</data>', raw)
    require(plistlib.dumps(parse(raw), sort_keys=False) == plistlib.dumps(config, sort_keys=False),
            'Configuration changed on XML round-trip')
    return raw


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--board', choices=[REFERENCE.name])
    parser.add_argument('--build', help='Optional macOS 26 build number, e.g. 25A354')
    parser.add_argument('--input', type=Path, required=True)
    parser.add_argument('--collection', type=Path, help='Read-only BootKernelExtensions.kc copy')
    parser.add_argument('--ioreg', type=Path, help='Also verify a full IOService snapshot')
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument('--audit-path', action='store_true', help='Compare only the marker to the discovered PCI path')
    action.add_argument('--check', action='store_true', help='Require a ready configuration')
    action.add_argument('--output', type=Path, help='New offline XML plist, never config.plist')
    args = parser.parse_args()
    require(args.input.is_file() and args.input.stat().st_size < LIMIT, 'Expected a small input file')
    config = parse(args.input.read_bytes())
    registry = topology.load_registry(args.ioreg) if args.ioreg else None
    if args.audit_path:
        require(registry is not None and not (args.collection or args.board or args.build),
                'Use --audit-path with --ioreg and --input only')
        report = topology.inspect(registry)
        host = report['opencore_path']
        require(host, 'Missing PCI root UID. No path comparison possible')
        print('Detected upstream path:', host)
        require(check_marker(config['DeviceProperties'], host, audit=True), 'No upstream marker in configuration')
        print('Marker matches the PCI path. Hardware, firmware and PCI policy remain unverified.')
        return
    require(args.board, 'Specify the reviewed --board')
    if args.build is not None:
        require(re.fullmatch(r'25[A-Z][0-9]+[a-z]?', args.build), 'Expected a macOS 26 build number (25...)')
    if args.collection:
        require(args.collection.is_file(), 'Missing kernel collection copy')
        with args.collection.open('rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as image:
            out = prepare(config, image, registry)
    else:
        out = prepare(config, registry=registry)
    data = encode(out)
    if args.check:
        require(plistlib.dumps(config) == plistlib.dumps(out), 'Kernel/Add or Kernel/Patch requires an update')
        print('Reference settings verified. This does not check the installed hardware or OS.')
    else:
        path = args.output
        require(path.suffix == '.plist' and path.name.casefold() != 'config.plist'
                and not {'efi', 'oc', 'volumes'}.intersection(p.casefold() for p in path.resolve().parts),
                'Use a new offline .plist outside EFI, OC and mounted volumes')
        with os.fdopen(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), 'wb') as f:
            f.write(data)
        print('New offline plist written. Verify with the matching ocvalidate before use.')
    print('Target: x86_64 macOS 26.x (Darwin 25.x). Thunderbolt ABI not verified by this tool.')
    if not args.collection:
        print('Configuration only. Check --collection from the target system before changing OS builds.')
    other = sum(p.get('Identifier') == OWNER and p.get('Enabled') is True and
                p.get('Base') != SYMBOL for p in out['Kernel']['Patch'])
    print('Other enabled IOPCIFamily rules to review:', other)
    print('Check other USB maps for UXHC overlap. Keep the XH00 map.')


if __name__ == '__main__':
    try:
        main()
    except (OSError, OverflowError, KeyError, TypeError, AttributeError):
        sys.exit('Check input files, schema and exclusive output path')
    except ValueError as problem:
        sys.exit(str(problem))
