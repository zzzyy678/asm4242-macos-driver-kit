"""One reviewed board description for the offline tools and disposable C++ build."""
from dataclasses import dataclass
from hashlib import sha256
import json
from pathlib import Path
import re
import struct

MIB = 1 << 20
ROOT_ID = '1b21:2421'
PORT_ID = '1b21:2423'
ENDPOINTS = (('1b21:2426', 0x0c0330), ('1b21:2425', 0x0c0340))
BAR_SIZES = ((0x8000,), (0x40000, 0x10000))
TYPES = (0x82000000, 0xc2000000, 0x81000000)
CAP_KEYS = ('IOPCIExpressCapabilities', 'IOPCIExpressDeviceCapabilities',
            'IOPCIExpressLinkCapabilities', 'IOPCIExpressSlotCapabilities')


def require(ok, message):
    if not ok:
        raise ValueError(message)


def oc_path(uid, hops):
    return f'PciRoot(0x{uid:X})' + ''.join(f'/Pci(0x{dev:X},0x{fn:X})' for dev, fn in hops)


def _hex(text, bits=32):
    require(isinstance(text, str) and re.fullmatch('[0-9a-f]{1,16}', text)
            and int(text, 16) < 1 << bits, 'Invalid profile number')
    return int(text, 16)


def _name(text):
    require(isinstance(text, str) and re.fullmatch('[A-Z_][A-Z_0-9]{3}', text), 'Invalid ACPI name')
    return text


@dataclass(frozen=True)
class Bridge:
    pci: str
    bdf: str
    dev: int
    fn: int
    first: int
    last: int
    role: int
    windows: tuple
    acpi: str
    service: str

    def ranges(self):
        return b''.join(struct.pack('<8I', *([kind, base >> 32, base & 0xffffffff] * 2),
                                    size >> 32, size & 0xffffffff)
                        for kind, (base, size) in zip(TYPES, self.windows))


def validate_windows(bridges, *, require_external=True):
    """Check the whole ancestry and all four siblings in the same address spaces."""
    root = len(bridges) - 5
    require(root >= 0, 'Missing PCI bridges')
    for i, b in enumerate(bridges):
        require(0 < b.first <= b.last <= 255, 'Invalid bus window')
        if i:
            parent = bridges[min(i-1, root)]
            require(parent.first < b.first and b.last <= parent.last, 'Bus outside parent')
        for k, (base, size) in enumerate(b.windows):
            unit = 4096 if k == 2 else MIB
            require((base == size == 0) or (base > 0 and size > 0 and (base | size) % unit == 0
                    and base + size <= (1 << (32, 64, 16)[k])), 'Invalid PCI window')
            if i and size:
                start, span = parent.windows[k]
                require(start <= base and base+size <= start+span, 'Window outside parent')
        low, high = b.windows[:2]
        require(not overlaps(low, high), 'Overlapping memory windows')
        if i > root:
            if require_external and i <= root+2:
                require(b.last-b.first >= 2 and b.windows[0][1] >= MIB, 'Insufficient port resources')
            for other in bridges[root+1:i]:
                require(b.last < other.first or other.last < b.first, 'Overlapping bus windows')
                require(not any(overlaps(a, c) for a, c in zip(b.windows, other.windows)),
                        'Overlapping sibling windows')


def overlaps(a, b):
    return bool(a[1] and b[1] and a[0] < b[0]+b[1] and b[0] < a[0]+a[1])


def bar_words(bridge, offsets, sizes):
    """Offsets are relative to the internal bridge, not to the chipset root."""
    base, size = bridge.windows[0]
    require(len(offsets) == len(sizes) and bridge.first == bridge.last, 'Invalid BAR count or bus')
    words, seen = [], []
    for i, (offset, length) in enumerate(zip(offsets, sizes)):
        require(type(offset) is int and 0 <= offset <= size-length and (base+offset) % length == 0
                and not any(overlaps((offset, length), other) for other in seen), 'Invalid endpoint BAR')
        seen.append((offset, length))
        words.extend((0x82000010 | (bridge.first << 16) | (i << 3), 0, base+offset, 0, length))
    return tuple(words)


def usb_map(data):
    """A missing wiring record never inherits the reference port numbers."""
    if data is None:
        return None
    require(isinstance(data, dict) and set(data) == {'model', 'ports'}
            and isinstance(data['model'], str) and re.fullmatch('[A-Za-z]+[0-9]+,[0-9]+', data['model'])
            and isinstance(data['ports'], list) and len(data['ports']) == 4, 'Invalid USB board data')
    ports, numbers = {}, set()
    for label, number, connector in data['ports']:
        require(label in ('SS01', 'SS02', 'HS01', 'HS02') and label not in ports
                and type(number) is int and 1 <= number <= 4 and number not in numbers
                and type(connector) is int and connector in (9, 10), 'Invalid USB wiring')
        numbers.add(number)
        raw = number.to_bytes(4, 'little')
        ports[label] = {'UsbConnector': connector, 'port': raw, 'usb-port-number': raw,
                        'usb-port-type': connector}
    for index in ('01', '02'):
        require(ports['SS'+index]['UsbConnector'] == ports['HS'+index]['UsbConnector'],
                'Inconsistent USB companion pair')
    return {'CFBundleIdentifier': 'com.apple.driver.AppleUSBHostMergeProperties',
            'IOClass': 'AppleUSBHostMergeProperties',
            'IOParentMatch': {'IOPropertyMatch': {'IOName': 'pci1b21,2426'}},
            'IOProbeScore': 5000, 'IOProviderClass': 'AppleUSBXHCIPCI',
            'IOProviderMergeProperties': {'kUSBMuxEnabled': True,
                                          'port-count': max(numbers).to_bytes(4, 'little'), 'ports': ports},
            'model': data['model']}


class Profile:
    def __init__(self, data):
        self.name = data['name']
        self.uid, self.marker = data['uid'], data['marker']
        require(type(self.uid) is int and 0 <= self.uid <= 0xffffffff and
                self.marker == 'ASM4242-Root016', 'Unexpected root data')
        self.firmware = tuple(data['firmware']) if data['firmware'] is not None else ('', '')
        require(self.firmware in (('', ''), ('IOACPIPlane:/_SB', 'M625')), 'Unknown firmware protocol')
        self.limits = tuple(_hex(data[k], 64) for k in ('mmio_limit', 'prefetch_limit'))
        low, high = (_hex(data[k], 64) for k in ('mmio', 'prefetch'))
        bus = data['bus']
        require(type(bus) is int and 0 <= bus < 255, 'Invalid root bus')
        root_name = _name(data['root'])
        location = _hex(data['root_location'])
        acpi = f'IOACPIPlane:/_SB/{root_name}@{location:x}'
        service = f'IOService:/AppleACPIPlatformExpert/{root_name}@{location:x}/AppleACPIPCI'
        rows = data['bridges']
        depth = len(rows)-4
        require(1 <= depth <= 4, 'Unsupported native ancestry depth')
        bridges = []
        for i, row in enumerate(rows):
            name, pci, dev, fn, first, last, m, mn, p, pn, io, n = row
            _name(name)
            require(re.fullmatch('[0-9a-f]{4}:[0-9a-f]{4}', pci) and
                    all(type(x) is int and x >= 0 for x in row[2:10])
                    and dev < 32 and fn < 8 and bus < first, 'Invalid bridge')
            if i >= depth:
                require((pci, dev, fn) == (PORT_ID, i-depth, 0), 'Wrong downstream function')
            else:
                require((pci == ROOT_ID) == (i == depth-1), 'Wrong upstream bridge')
            role = 0x32 if i < depth-1 else 0x31 if i == depth-1 else 0x30 if i < depth+2 else 0
            windows = ((low+m*MIB if mn else 0, mn*MIB), (high+p*MIB if pn else 0, pn*MIB),
                       (_hex(io), _hex(n)))
            location = f'{dev:x}' + (f',{fn:x}' if fn else '')
            b = Bridge(pci, f'{bus}:{dev}:{fn}({first}:{last})', dev, fn, first, last, role, windows,
                       f'{acpi}/{name}@{dev<<16|fn:x}', f'{service}/{name}@{location}')
            bridges.append(b)
            if i < depth:
                bus, acpi, service = first, b.acpi, b.service+'/IOPP'
        self.bridges = tuple(bridges)
        validate_windows(bridges)
        for (start, span), limit in zip(bridges[0].windows, self.limits):
            require(start+span <= limit, 'Root exceeds platform budget')
        self.path = oc_path(self.uid, [(b.dev, b.fn) for b in bridges[:depth]])
        self.placeholders = tuple(f'{b.acpi}/{_name(name)}@0'
                                  for b, name in zip(bridges[-4:-2], data['placeholders']))
        require(len(self.placeholders) == len(data['placeholders']) == 2, 'Expected two placeholders')
        nhi = _name(data['nhi'])
        self.nhi = f'{bridges[-1].acpi}/{nhi}@0'
        router = (f'{bridges[-1].service}/IOPP/{nhi}@0/ASM4242PollHAL/AppleThunderboltNHI/'
                  'IOThunderboltController/IOThunderboltPort@5/IOThunderboltSwitchUSB4/IOThunderboltPort@')
        self.reverse = (router+'6', router+'7')
        self.endpoints = tuple(f'{b.first}:0:0' for b in bridges[-2:])
        offsets = data['bar_offsets']
        require(len(offsets) == 2, 'Expected xHCI and NHI BAR offsets')
        self.bars = tuple(bar_words(b, [_hex(o) for o in row], sizes)
                          for b, row, sizes in zip(bridges[-2:], offsets, BAR_SIZES))
        self.usb = usb_map(data.get('usb'))
        self.caps = tuple(tuple(_hex(v) for v in group) for group in data['capabilities'])
        require(len(self.caps) == len(rows)+2 and all(len(c) == 4 for c in self.caps),
                'Unexpected capability table')


SOURCE = Path(__file__).resolve().parents[1] / 'profiles' / 'X870-I.json'
# A board file is data, never an authorization flag. Replacing the file or
# refreshing the source manifest alone must not opt a layout into M625.
REVIEWED = '18f37e0a61c6237bc5ad4ae9ac12ec837764e3ebbed9ecf00f297121c195018a'


def reviewed_profile(data):
    canonical = json.dumps(data, sort_keys=True, separators=(',', ':')).encode()
    require(sha256(canonical).hexdigest() == REVIEWED, 'Board layout has not been reviewed')
    return Profile(data)


REFERENCE = reviewed_profile(json.loads(SOURCE.read_text()))


def render(profile):
    """Only the in-tree reference can enter a kernel build. No registry input is compiled."""
    pad = 8-len(profile.bridges)
    lines = ['#pragma once', '// Generated by tools/board_profile.py in the build directory.']
    if profile is not REFERENCE:
        lines.extend(['#ifdef KERNEL', '#error Offline profile only', '#endif'])
    lines.extend(['namespace Budget036 {', f'constexpr unsigned firstBridge={pad};',
                  f'constexpr char tag[]="{profile.marker}";',
                  f'constexpr U lowLimit={profile.limits[0]:#x}ULL, highLimit={profile.limits[1]:#x}ULL;',
                  'constexpr Bridge path[]={'])
    lines.extend(['    {},']*pad)
    for b in profile.bridges:
        vendor, device = b.pci.split(':')
        windows = ','.join(f'{{{kind:#x}U,{base:#x}ULL,{size:#x}ULL}}'
                           for kind, (base, size) in zip(TYPES, b.windows))
        lines.append('    {"%s",0x%s%s,%d,%d,%d,%d,%d,{%s}},' %
                     (b.bdf, device, vendor, b.dev, b.fn, b.role, b.first, b.last, windows))
    lines.append('};')
    for name, words in zip(('usbBar', 'nhiBars'), profile.bars):
        lines.append('constexpr Word '+name+'[]={'+','.join(hex(x) for x in words)+'};')
    lines.extend(['}', 'namespace Board049 {',
                  'constexpr bool reviewed='+('true' if profile is REFERENCE else 'false')+';',
                  f'constexpr char firmware[]="{profile.firmware[0]}", method[]="{profile.firmware[1]}";'])
    for name, values in [('paths', ['']*pad+[b.acpi for b in profile.bridges]+[profile.nhi]),
                         ('endpoints', profile.endpoints), ('placeholders', profile.placeholders),
                         ('forward061', [b.service for b in profile.bridges[-4:-2]]),
                         ('reverse061', profile.reverse)]:
        lines.append('constexpr const char *'+name+'[]={'+','.join(map(json.dumps, values))+'};')
    lines.extend(['}', 'namespace Scope038 {', 'constexpr Capability053 board053[]={'])
    lines.extend(['    {},']*pad)
    for words in profile.caps:
        lines.append('    {'+','.join(hex(x) for x in words)+'},')
    return '\n'.join(lines+['};', '}', ''])
