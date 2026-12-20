"""Derive offline ASM4242 board data from two IOService reads around an IODeviceTree read."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
import subprocess
import sys

from board_profile import CAP_KEYS, MIB, Profile, REFERENCE, require
import topology as t

ID = 'IORegistryEntryID'
NAME = r'[A-Z_][A-Z_0-9]{3}'
ROOT = re.compile(r'IOACPIPlane:/_SB/('+NAME+r')@([0-9a-f]{1,8})/'+NAME+r'@[0-9a-f]+')
LEAF = re.compile(r'/('+NAME+r')@([0-9a-f]{1,8})')


def paths_and_counts(tree):
    roots = [tree] if isinstance(tree, dict) else tree
    require(isinstance(roots, list) and all(isinstance(n, dict) for n in roots), 'Invalid registry plane')
    paths = list(t.walk(roots))
    counts = Counter(p[-1][ID] for p in paths if type(p[-1].get(ID)) is int)
    return paths, counts


def identity(node, counts):
    value = node.get(ID)
    require(type(value) is int and 0 < value < 2**64 and counts[value] == 1, 'Missing or repeated registry identity')
    return value


def child_name(parent, node, adr):
    path = node.get('acpi-path')
    match = isinstance(path, str) and path.startswith(parent) and LEAF.fullmatch(path[len(parent):])
    require(match and int(match[2], 16) == adr, 'Missing or inconsistent ACPI child')
    return match[1]


def placeholders(tree, upstream, ports, host_ids):
    """Use registry IDs only in memory to connect each PCI bridge to its DT placeholder."""
    paths, counts = paths_and_counts(tree)
    matches = [p[-1] for p in paths if p[-1].get(ID) == upstream[ID]]
    require(len(matches) == 1, 'Missing or ambiguous device-tree upstream bridge')
    parent = matches[0]
    identity(parent, counts)
    names = []
    for expected in [upstream, *ports]:
        matches = [parent] if expected is upstream else [n for n in t.children(parent) if n.get(ID) == expected[ID]]
        require(len(matches) == 1, 'Device-tree port belongs to another bridge')
        n = matches[0]
        identity(n, counts)
        t.direct(n)
        require(n.get(t.CLASS) == t.PCI and t.pci_id(n) == t.pci_id(expected)
                and n.get('acpi-path') == expected.get('acpi-path'), 'PCI and device-tree identities disagree')
        if expected is upstream:
            continue
        stubs = t.children(n)
        require(len(stubs) == 1 and stubs[0].get(t.CLASS) == 'IORegistryEntry'
                and not t.children(stubs[0]), 'No unique empty-port placeholder')
        require(identity(stubs[0], counts) not in host_ids, 'Placeholder collides with host service')
        t.direct(stubs[0])
        names.append(child_name(n['acpi-path'], stubs[0], 0))
    return names


def snapshot(tree):
    path = t.controller(tree)
    uid, source, _, ancestry = t.route(path, None)
    ports, endpoints = t.functions(ancestry[-1])
    bridges = ancestry+ports
    require(source == 'registry', 'A recorded ACPI root UID is required')
    require(1 <= len(ancestry) <= 4, 'Native host model supports one to four PCI hops')
    _, counts = paths_and_counts(tree)
    # Pin every PCI device and every intervening IOPP, including both internal functions.
    root = next(i for i, n in enumerate(path) if n.get(t.CLASS) == 'AppleACPIPCI')
    ids = [identity(n, counts) for n in path[root-1:root+1]]
    for node in bridges+endpoints:
        require(all(isinstance(node.get(k), bytes) and len(node[k]) == 4
                    for k in ('vendor-id','device-id','class-code')), 'Expected PCI identity as Data')
    for bridge in bridges:
        buses = [n for n in t.children(bridge) if n.get(t.CLASS) == t.IOPP]
        require(len(buses) == 1, 'Missing or ambiguous bridge provider')
        t.direct(buses[0])
        ids.extend(identity(n, counts) for n in (bridge, buses[0]))
    ids.extend(identity(n, counts) for n in endpoints)
    require(len(set(ids)) == len(ids), 'Shared provider in host topology')
    for port in ports[:2]:
        slot, link = (port.get('IOPCIExpress'+k+'Status') for k in ('Slot','Link'))
        require(type(slot) is int and slot == 0 and type(link) is int and link == 0x1011
                and not any(k in port for k in ('IOPCIOnline','IOPCITunnelBootDefer')),
                'External port occupied or status unavailable')
        t.branch(port, 0)
    return ids, uid, bridges, endpoints


def describe(value, device_tree):
    ids, uid, bridges, endpoints = value
    # Inventory may include empty external windows before reservation. Profile()
    # below always performs the stricter check before returning a candidate.
    plan, offsets = t.resource_plan(bridges, endpoints, require_external=False)
    host = len(bridges)-5
    first = bridges[0].get('acpi-path')
    root = isinstance(first, str) and ROOT.fullmatch(first)
    require(root, 'Missing or unsupported ACPI root path')
    base = first.rsplit('/', 1)[0]
    stubs = placeholders(device_tree, bridges[host], bridges[-4:-2], ids)
    low, high = plan[0].windows[:2]
    rows = []
    for i, (n, b) in enumerate(zip(bridges, plan)):
        parent = base if not i else bridges[min(i-1, host)]['acpi-path']
        name = child_name(parent, n, b.dev << 16 | b.fn)
        row = [name, b.pci, b.dev, b.fn, b.first, b.last]
        for (start, size), (origin, _) in zip(b.windows, (low, high)):
            row.extend([(start-origin)//MIB if size else 0, size//MIB])
        row.extend(format(number, 'x') for number in b.windows[2])
        rows.append(row)
    caps = []
    for i, node in enumerate(bridges+endpoints):
        group = [node.get(k, 0) for k in CAP_KEYS]
        require(all(type(x) is int and 0 <= x < 2**32 for x in group) and all(group[:3]),
                'Missing PCIe capabilities')
        express, device, link, slot = group
        external = host < i <= host+2
        reports = bool((express & 0xf0) in (0x40,0x60) and link & 0x100000
                       and (not express & 0x100 or slot & 0x40))
        require(external == reports and device & 7 == (0 if external else 2),
                'Unexpected link reporting or payload capabilities')
        caps.append([format(x, 'x') for x in group])
    # Limits describe observed allocations only. Never infer platform headroom,
    # a mailbox protocol, connector wiring, or an SMBIOS model from them.
    marked = bridges[host].get(REFERENCE.marker) == b'\x01'
    data = dict(name='offline-candidate', root=root[1], root_location=root[2], uid=uid,
                bus=t.address(bridges[0])[0][0], marker=REFERENCE.marker if marked else None,
                firmware=None, usb=None,
                nhi=child_name(bridges[-1]['acpi-path'], endpoints[1], 0), placeholders=stubs,
                mmio=format(low[0], 'x'), mmio_limit=format(sum(low), 'x'),
                prefetch=format(high[0], 'x'), prefetch_limit=format(sum(high), 'x'),
                bridges=rows, capabilities=caps,
                bar_offsets=[[format(x, 'x') for x in row] for row in offsets])
    return data


def capture(before, device_tree, after):
    """Round-trip both observations through the profile validator, without creating an approved profile."""
    before_report = t.inspect(before)
    result = before_report.copy()
    result.update(candidate=None, review_required=['firmware', 'usb-wiring', 'platform-budget'])
    try:
        first, second = snapshot(before), snapshot(after)
        require(first[0] == second[0], 'PCI identities changed between reads')
        require(before_report == t.inspect(after), 'PCI evidence changed between reads')
        require('conflicting-marker' not in before_report['differences'], 'Conflicting allocation marker')
        data = describe(first, device_tree)
        require(describe(second, device_tree) == data, 'Board layout changed between reads')
        if data['marker'] is None or before_report['allocation_error']:
            result['unconfigured'] = data
            raise ValueError('Unconfigured layout recorded for review only')
        profile = Profile(data)
        for tree in (before, after):
            report = t.inspect(tree, profile=profile)
            require(not report['differences'], 'Allocation, marker or PCI properties differ from driver requirements')
        result['candidate'] = data
    except ValueError as error:
        result['capture_error'] = str(error)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--snapshots', nargs=3, type=Path, metavar=('BEFORE', 'DEVICE_TREE', 'AFTER'),
                        help='Saved registry plists in capture order. Default reads this machine only.')
    args = parser.parse_args()
    files = args.snapshots or (None, None, None)
    planes = ('IOService', 'IODeviceTree', 'IOService')
    result = capture(*(t.load_registry(f, plane) for f, plane in zip(files, planes)))
    print(json.dumps(result, indent=2))
    return int(result['candidate'] is None)


if __name__ == '__main__':
    try:
        sys.exit(main())
    except ValueError as error:
        sys.exit('Capture stopped. '+str(error))
    except (OSError, TypeError, RecursionError, subprocess.SubprocessError):
        sys.exit('Unable to capture registry planes')
