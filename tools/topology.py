"""Read-only ASM4242 PCI discovery. Never output the input registry or create an EFI."""
import argparse
import json
from pathlib import Path
import plistlib
import re
import struct
import subprocess
import sys

from board_profile import (BAR_SIZES, Bridge, CAP_KEYS, ENDPOINTS, PORT_ID, REFERENCE, ROOT_ID,
                           TYPES, bar_words, oc_path, require, validate_windows)

CLASS = 'IOObjectClass'
CHILDREN = 'IORegistryEntryChildren'
PCI = 'IOPCIDevice'
IOPP = 'IOPCI2PCIBridge'
LIMIT = 128 << 20


def load_registry(source=None, plane='IOService'):
    if source is not None:
        require(source.is_file() and source.stat().st_size <= LIMIT, 'Invalid IOService file or size')
        raw = source.read_bytes()
    else:
        require(plane in ('IOService', 'IODeviceTree'), 'Unknown registry plane')
        raw = subprocess.check_output(['/usr/sbin/ioreg', '-a', '-l', '-p', plane],
                                      stderr=subprocess.DEVNULL, timeout=20)
    try:
        require(len(raw) <= LIMIT, 'IOService input too large')
        roots = plistlib.loads(raw)
    except Exception:
        raise ValueError('Cannot decode IOService plist') from None
    return roots


def children(node):
    nodes = node.get(CHILDREN, [])
    require(isinstance(nodes, list) and all(isinstance(n, dict) for n in nodes), 'Invalid IOService tree')
    return nodes


def walk(nodes, ancestors=()):
    require(len(ancestors) < 128, 'Excessive registry depth')
    for n in nodes:
        path = ancestors+(n,)
        yield path
        yield from walk(children(n), path)


def word(value):
    if isinstance(value, bytes) and len(value) == 4:
        return int.from_bytes(value, 'little')
    if type(value) is int and 0 <= value <= 0xffffffff:
        return value
    return None


def pci_id(node):
    vendor, device = word(node.get('vendor-id')), word(node.get('device-id'))
    if vendor is not None and device is not None and 0 < vendor < 65535 and device < 65535:
        return f'{vendor:04x}:{device:04x}'
    return None


def direct(node):
    require(not any(k in node for k in ('IOPCITunnelID', 'IOPCITunnelled', 'Terminate Reason')),
            'Tunnel or terminating provider in controller ancestry')


def address(node):
    """pcidebug is decimal B:D:F. OF reg is little-endian phys.hi plus four cells."""
    debug, reg = node.get('pcidebug'), node.get('reg')
    bdf = span = None
    if 'pcidebug' in node:
        match = isinstance(debug, str) and re.fullmatch(
            r'([0-9]{1,3}):([0-9]{1,2}):([0-9])(?:\(([0-9]{1,3}):([0-9]{1,3})\))?', debug)
        require(match, 'Malformed PCI address')
        bdf = tuple(map(int, match.groups()[:3]))
        require(bdf[0] < 256 and bdf[1] < 32 and bdf[2] < 8, 'Invalid PCI address')
        if match[4]:
            span = (int(match[4]), int(match[5]))
            require(bdf[0] < span[0] <= span[1] <= 255, 'Invalid bus window')
    if 'reg' in node:
        require(isinstance(reg, bytes) and reg and len(reg) % 20 == 0, 'Invalid PCI reg')
        hi = int.from_bytes(reg[:4], 'little')
        require(not hi & 0xff0000ff, 'Missing PCI configuration address')
        fields = (hi >> 16, (hi >> 11) & 31, (hi >> 8) & 7)
        require(bdf is None or fields == bdf, 'PCI address sources disagree')
        bdf = fields
    require(bdf is not None, 'Missing PCI address')
    return bdf, span


def function(node, ident, code):
    direct(node)
    require(node.get(CLASS) == PCI and pci_id(node) == ident and ident
            and word(node.get('class-code')) == code, 'Wrong PCI identity or class')
    bdf, span = address(node)
    require(code == 0x060400 or span is None, 'Unexpected endpoint bus window')
    return bdf, span


def branch(node, count):
    buses = children(node)
    require(len(buses) == 1 and buses[0].get(CLASS) == IOPP, 'Missing or ambiguous PCI bus')
    direct(buses[0])
    devices = children(buses[0])
    require(len(devices) == count, 'Incomplete or ambiguous ASM4242 branch')
    return devices


def on_bus(parent, bdf, span):
    if parent:
        require(parent[0] == bdf[0] and (not span or span[1] <= parent[1]),
                'PCI bus does not belong to parent')


def functions(up):
    """Return port functions 0..3, then xHCI and NHI. Ignore external tunnel contents."""
    _, parent = function(up, ROOT_ID, 0x060400)
    ports = [None]*4
    for port in branch(up, 4):
        bdf, span = function(port, PORT_ID, 0x060400)
        on_bus(parent, bdf, span)
        _, dev, fn = bdf
        require(dev < 4 and fn == 0 and ports[dev] is None, 'Wrong or duplicate port function')
        ports[dev] = port
    require(len({address(p)[0][0] for p in ports}) == 1, 'Split downstream bus')
    endpoints = []
    for port, (identity, code) in zip(ports[2:], ENDPOINTS):
        leaf, = branch(port, 1)
        bdf, _ = function(leaf, identity, code)
        require(bdf[1:] == (0, 0), 'Wrong endpoint location')
        on_bus(address(port)[1], bdf, None)
        endpoints.append(leaf)
    return ports, endpoints


def controller(tree):
    roots = [tree] if isinstance(tree, dict) else tree
    require(isinstance(roots, list) and all(isinstance(n, dict) for n in roots), 'Invalid registry root')
    candidates = [p for p in walk(roots) if p[-1].get(CLASS) == PCI and pci_id(p[-1]) == ROOT_ID]
    require(candidates, 'No ASM4242 upstream bridge found')
    require(len(candidates) == 1, 'Multiple ASM4242 bridges. No automatic selection')
    path = candidates[0]
    for node in path:
        direct(node)
    return path


def root_uid(root, supplied):
    # Neither a root bus number nor an ACPI name encodes _UID.
    found = set()
    for key in ('_UID', 'acpi-uid'):
        if key not in root:
            continue
        value = root[key]
        if isinstance(value, bytes):
            try:
                value = value.removesuffix(b'\x00').decode('ascii')
            except UnicodeError:
                raise ValueError('Invalid ACPI root UID') from None
        if isinstance(value, str) and re.fullmatch(r'[0-9]{1,10}|0[xX][a-fA-F0-9]{1,8}', value):
            value = int(value, 16 if value[:2].lower() == '0x' else 10)
        require(type(value) is int and 0 <= value <= 0xffffffff, 'Invalid ACPI root UID')
        found.add(value)
    require(len(found) <= 1, 'Conflicting ACPI root UIDs')
    if supplied is not None:
        require(type(supplied) is int and 0 <= supplied <= 0xffffffff
                and (not found or supplied in found), 'Invalid or conflicting supplied UID')
    return (found.pop(), 'registry') if found else (supplied, 'manual' if supplied is not None else 'missing')


def route(path, supplied):
    roots = [i for i, n in enumerate(path) if n.get(CLASS) == 'AppleACPIPCI']
    require(len(roots) == 1 and roots[0] > 0, 'Missing or ambiguous AppleACPIPCI root')
    index = roots[0]
    require(path[index-1].get(CLASS) == 'IOACPIPlatformDevice'
            and not any(n.get(CLASS) == PCI for n in path[:index]), 'Unknown or nested PCI root')
    uid, source = root_uid(path[index-1], supplied)
    chain = path[index+1:]
    require(len(chain) % 2 == 1 and all(n.get(CLASS) == IOPP for n in chain[1::2]),
            'Broken PCI ancestry')
    hops, parent = [], None
    for bus, bridge in zip(path[index::2], chain[::2]):
        bdf, span = function(bridge, pci_id(bridge), 0x060400)
        on_bus(parent, bdf, span)
        for sibling in children(bus):
            if sibling is not bridge and sibling.get(CLASS) == PCI:
                require(address(sibling)[0][1:] != bdf[1:], 'Ambiguous PCI hop')
        hops.append(bdf[1:])
        parent = span
    return uid, source, hops, list(chain[::2])


def windows(node):
    raw = node.get('ranges')
    require(isinstance(raw, bytes) and len(raw) == 96, 'Missing or unsupported bridge ranges')
    result = []
    for kind, group in zip(TYPES, struct.iter_unpack('<8I', raw)):
        require(group[0] == kind and group[:3] == group[3:6], 'Unsupported translated PCI window')
        result.append((group[1] << 32 | group[2], group[6] << 32 | group[7]))
    return tuple(result)


def resource_plan(bridges, endpoints, *, require_external=True):
    plan = []
    for n in bridges:
        (_, dev, fn), span = address(n)
        require(span, 'Missing secondary and subordinate bus numbers')
        plan.append(Bridge(pci_id(n), n['pcidebug'], dev, fn, *span, n.get('IOPCIHPType'),
                           windows(n), '', ''))
    validate_windows(plan, require_external=require_external)
    offsets = []
    for n, b, sizes in zip(endpoints, plan[-2:], BAR_SIZES):
        raw = n.get('assigned-addresses')
        require(isinstance(raw, bytes) and len(raw) == len(sizes)*20, 'Missing endpoint BARs')
        row = [entry[2]-b.windows[0][0] for entry in struct.iter_unpack('<5I', raw)]
        words = bar_words(b, row, sizes)
        require(raw == struct.pack('<%dI' % len(words), *words), 'Invalid endpoint BAR')
        offsets.append(row)
    return plan, offsets


def allocation(bridges, endpoints):
    plan, _ = resource_plan(bridges, endpoints)
    return [dict(bus_count=b.last-b.first+1, memory_bytes=b.windows[0][1],
                 prefetch_bytes=b.windows[1][1]) for b in plan[-4:-2]]


def differences(path, bridges, endpoints, profile):
    result = []
    for i, n in enumerate(bridges+endpoints):
        if (n.get('IOPCIResourced') is not True or
                (i < len(bridges) and (n.get('IOPCIConfigured') is not True or 'assigned-addresses' in n)) or
                (i >= len(bridges) and ('ranges' in n or 'IOPCIHPType' in n)) or
                any(k in n for k in ('IOPCIHotPlug', 'IOPCILinkChange', 'PCIHotplugCapable',
                                     'pci-splay-mask', 'pci-max-payload-size', 'pci-ep-max-read-request-size'))):
            result.append('pci-properties')
        external = len(bridges)-4 <= i < len(bridges)-2
        if n.get('IOPCITunnelLinkChange') is not (True if external else None):
            result.append('port-role')
    if path != profile.path:
        result.append('opencore-path')
    if len(bridges) != len(profile.bridges):
        result.append('bridge-depth')
    # Align at the controller when a board has more or fewer chipset bridges.
    for n, b in zip(reversed(bridges), reversed(profile.bridges)):
        if pci_id(n) != b.pci:
            result.append('bridge-id')
        if n.get('acpi-path') != b.acpi:
            result.append('acpi-path')
        if n.get('pcidebug') != b.bdf or n.get('ranges') != b.ranges():
            result.append('allocation')
        if n.get('IOPCIHPType') != (b.role or None):
            result.append('port-role')
    if endpoints[1].get('acpi-path') != profile.nhi:
        result.append('acpi-path')
    for n, bdf, bars in zip(endpoints, profile.endpoints, profile.bars):
        if n.get('pcidebug') != bdf or n.get('assigned-addresses') != struct.pack('<%dI' % len(bars), *bars):
            result.append('allocation')
    for n, caps in zip(reversed(bridges+endpoints), reversed(profile.caps)):
        if any(n.get(k) != (v or None) for k, v in zip(CAP_KEYS, caps)):
            result.append('capabilities')
    return result


def inspect(tree, supplied_uid=None, profile=REFERENCE):
    path = controller(tree)
    uid, source, hops, ancestry = route(path, supplied_uid)
    ports, endpoints = functions(path[-1])
    bridges = ancestry+ports
    host = oc_path(uid, hops) if uid is not None else None
    gaps = differences(host, bridges, endpoints, profile)
    if source != 'registry':
        gaps.append('root-uid')
    marked = profile.marker in path[-1]
    if not marked:
        gaps.append('missing-marker')
    if ((marked and path[-1][profile.marker] != b'\x01') or
            any((n is not path[-1] and profile.marker in n) or 'PCI-Thunderbolt' in n
                or 'ASM4242-Port016' in n for n in bridges+endpoints)):
        gaps.append('conflicting-marker')
    try:
        resources, problem = allocation(bridges, endpoints), None
    except ValueError as error:
        resources, problem = None, str(error)
        gaps.append('allocation')
    # Only numbers, constructed paths, and fixed diagnostic strings leave the parser.
    return dict(mode='read-only', root_uid_source=source, opencore_path=host,
                upstream_ids=[pci_id(n) for n in ancestry],
                pci_hops=hops, reference=profile.name, differences=sorted(set(gaps)),
                external_windows=resources, allocation_error=problem)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--ioreg', type=Path, help='Full IOService plist instead of local ioreg')
    parser.add_argument('--root-uid', type=lambda v: int(v, 0), help='Preview only if _UID is absent')
    args = parser.parse_args()
    result = inspect(load_registry(args.ioreg), args.root_uid)
    print(json.dumps(result, indent=2))
    return int(bool(result['differences']))


if __name__ == '__main__':
    try:
        sys.exit(main())
    except ValueError as err:
        sys.exit('Discovery stopped. '+str(err))
    except (OSError, subprocess.SubprocessError, RecursionError, TypeError):
        sys.exit('Unable to inspect IOService')
