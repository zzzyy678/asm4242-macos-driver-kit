"""Rebuild IOService samples from independent, redacted C++ regression tables."""
from copy import deepcopy
from pathlib import Path
import re
import struct

HERE = Path(__file__).parent
CHILD = 'IORegistryEntryChildren'


def service(cls, children, number):
    return {'IOObjectClass': cls, 'IORegistryEntryID': number, CHILD: list(children),
            'IORegistryEntryName': 'synthetic', 'unrelated': 'private-fixture'}


def samples(table='bounded036'):
    source = (HERE/'layouts036.inc').read_text()
    raw = source.split(' '+table+'[]={', 1)[1].split('};', 1)[0]
    rows = re.findall(r'\{"([^"]+)",([^"}]+),"([0-9a-f]+)"\}', raw)
    names = re.findall(r'"([^"]+)"', (HERE/'acpi038.inc').read_text())
    caps = re.findall(r'\{([0-9,]+)\}', source.split(' observed053[10][4]={')[1])
    assert len(rows) == len(caps) == 10 and len(names) == 9
    devices = []
    for i, (debug, numbers, payload) in enumerate(rows):
        pci, code, dev, fn, role, link, tag = [int(n, 0) for n in numbers.split(',')]
        bus = int(debug.split(':')[0])
        node = service('IOPCIDevice', [], 100+i)
        node.update({'vendor-id': struct.pack('<I', pci & 65535), 'device-id': struct.pack('<I', pci >> 16),
                     'class-code': struct.pack('<I', code), 'pcidebug': debug,
                     'reg': struct.pack('<5I', bus << 16 | dev << 11 | fn << 8, 0, 0, 0, 0),
                     'IOPCIResourced': True})
        if i != 8:
            node['acpi-path'] = names[min(i, 8)]
        if role:
            node['IOPCIHPType'] = role
        if tag:
            node['ASM4242-Root016'] = b'\x01'
        if link:
            node['IOPCITunnelLinkChange'] = True
        for key, value in zip(('Capabilities', 'DeviceCapabilities', 'LinkCapabilities', 'SlotCapabilities'),
                              map(int, caps[i].split(','))):
            if value:
                node['IOPCIExpress'+key] = value
        node['ranges' if i < 8 else 'assigned-addresses'] = bytes.fromhex(payload)
        if i < 8:
            node['IOPCIConfigured'] = True
            node[CHILD] = [service('IOPCI2PCIBridge', [], 200+i)]
        if i:
            parent = i-1 if i < 4 else 3 if i < 8 else i-2
            devices[parent][CHILD][0][CHILD].append(node)
        devices.append(node)
    root = service('IOACPIPlatformDevice', [service('AppleACPIPCI', [devices[0]], 400)], 401)
    root['acpi-uid'] = b'0\0'
    return root, devices


def live_tree(ports, nhi):
    """Preserve each test's endpoint, media and service IDs in a complete PCI host."""
    _, nodes = samples()
    for target, original in zip([*ports, nhi], (nodes[4], nodes[5], nodes[9])):
        for k, v in original.items():
            target.setdefault(k, v)
    bus = nodes[3][CHILD][0]
    bus[CHILD][:2] = ports
    nodes[7][CHILD][0][CHILD] = [nhi]
    return nodes[3], bus


def planes(table='bounded036', short=False):
    root, d = samples(table)
    if short:
        root['acpi-uid'] = '9'
        root[CHILD][0][CHILD] = [d[2]]
        d[2].update({'vendor-id': struct.pack('<I', 0x8086), 'device-id': struct.pack('<I', 0x1234)})
        debug = ['0:28:3(111:244)', '111:0:0(112:244)', '112:0:0(180:244)', '112:1:0(115:179)',
                 '112:2:0(114:114)', '112:3:0(113:113)', '114:0:0', '113:0:0']
        for i in range(2, 10):
            n = d[i]
            n['pcidebug'] = debug[i-2]
            bus, dev, fn = map(int, debug[i-2].split('(')[0].split(':'))
            n['reg'] = struct.pack('<5I', bus<<16 | dev<<11 | fn<<8, 0, 0, 0, 0)
            if i != 8:
                old = n['acpi-path'].split('DP00@0')[1]
                n['acpi-path'] = ('IOACPIPlane:/_SB/PC02@0/RP05@1c0003' +
                                  old.replace('U4UP','BRG0').replace('U4P','BPD').replace('UHI0','NHI0'))
            if i < 8:
                raw = bytearray(n['ranges'])
                for offset in (11,23):
                    raw[offset] += 0x10
                if i < 6:
                    for offset in (36,48):
                        raw[offset] += 1
                n['ranges'] = bytes(raw)
            else:
                raw = bytearray(n['assigned-addresses'])
                for offset in range(0, len(raw), 20):
                    raw[offset+2] -= 11
                    raw[offset+11] += 0x10
                n['assigned-addresses'] = bytes(raw)
    tree = deepcopy(d[3])
    tree[CHILD] = []
    for i, port in enumerate(d[4:6]):
        port.update(IOPCIExpressSlotStatus=0, IOPCIExpressLinkStatus=0x1011)
        stub = service('IORegistryEntry', [], 500+i)
        name = f'STB{i}' if short else f'UP{i}D'
        stub['acpi-path'] = port['acpi-path']+'/'+name+'@0'
        child = deepcopy(port)
        child[CHILD] = [stub]
        tree[CHILD].append(child)
    return root, tree, d


def move_bar(n, offset, delta):
    raw = bytearray(n['assigned-addresses'])
    value, = struct.unpack_from('<I', raw, offset)
    struct.pack_into('<I', raw, offset, value+delta)
    n['assigned-addresses'] = bytes(raw)
