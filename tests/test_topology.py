"""Offline cross-board discovery, allocation and refusal checks."""
from copy import deepcopy
import json
from pathlib import Path
import plistlib
import struct
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import board_profile as bp
import opencore as oc
import topology as t
import capture_board
from registry049 import CHILD, samples, planes, move_bar


def other_profile():
    root, tree, devices = planes(short=True)
    move_bar(devices[8], 8, 0x8000)
    move_bar(devices[9], 8, 0x40000)
    move_bar(devices[9], 28, 0x60000)
    return capture_board.capture(root, tree, deepcopy(root))['candidate']


def moved():
    root, d = samples()
    root['acpi-uid'] = '0x9'
    root[CHILD][0][CHILD] = [d[2]]
    d[2].update({'vendor-id': 0x8086, 'device-id': 0x1234, 'pcidebug': '0:28:3(122:255)',
                 'reg': struct.pack('<5I', 28<<11 | 3<<8, 0, 0, 0, 0)})
    for n in d[2:]:
        n.pop('acpi-path', None)
    return root, d


class Discovery(unittest.TestCase):
    def test_reference_from_independent_capture(self):
        root, d = samples()
        d[3][CHILD][0][CHILD].reverse()
        result = t.inspect(root)
        self.assertEqual(result['differences'], [])
        self.assertEqual(result['opencore_path'], 'PciRoot(0x0)/Pci(0x2,0x1)'+'/Pci(0x0,0x0)'*3)
        self.assertEqual(result['external_windows'], [
            dict(bus_count=65, memory_bytes=4194304, prefetch_bytes=8388608)]*2)
        self.assertEqual(t.inspect([root]), result)

    def test_path_stable_across_allocation(self):
        root, _ = samples('original036')
        result = t.inspect(root)
        self.assertEqual(result['opencore_path'], oc.HOST)
        self.assertEqual(result['differences'], ['allocation', 'missing-marker', 'port-role'])
        self.assertIn('Insufficient', result['allocation_error'])

    def test_other_root_and_parent_depth(self):
        root, d = moved()
        result = t.inspect(root)
        self.assertEqual(result['opencore_path'], 'PciRoot(0x9)/Pci(0x1C,0x3)/Pci(0x0,0x0)')
        self.assertIn('bridge-depth', result['differences'])
        self.assertIsNone(result['allocation_error'])
        # Same ASIC and window sizes on a different board never authorize a file update.
        with self.assertRaisesRegex(ValueError, 'profile'):
            oc.prepare({}, registry=root)
        candidate = result['opencore_path']
        props = {'Add': {candidate.replace('0x1C', '0x1c'): {oc.TAG: b'\x01'}}, 'Delete': {}}
        self.assertTrue(oc.check_marker(props, candidate, audit=True))
        props['Add'][candidate] = {}
        with self.assertRaises(ValueError):
            oc.check_marker(props, candidate, audit=True)
        d[2].pop('reg')
        d[3].pop('pcidebug')
        self.assertEqual(t.inspect(root)['opencore_path'], result['opencore_path'])
        self.assertIsNone(t.inspect(root)['external_windows'])

    def test_unknown_uid_is_never_zero_by_default(self):
        root, _ = samples()
        del root['acpi-uid']
        self.assertIsNone(t.inspect(root)['opencore_path'])
        self.assertEqual(t.inspect(root, 0)['differences'], ['root-uid'])
        root['_UID'] = 1
        self.assertEqual(t.inspect(root)['root_uid_source'], 'registry')
        with self.assertRaises(ValueError):
            t.inspect(root, 0)
        for value in (True, '1x', -1, 2**32, 0, b'\xff'):
            root['acpi-uid'] = value
            with self.assertRaises(ValueError):
                t.inspect(root)

    def test_multiple_or_foreign_controllers(self):
        root, d = samples()
        for test in ([], [root, deepcopy(root)], d[3], d[8]):
            with self.assertRaises(ValueError):
                t.inspect(test)
        for node in [d[0], d[3], d[6], d[7], d[8], d[9], d[3][CHILD][0]]:
            node['IOPCITunnelled'] = True
            with self.assertRaises(ValueError):
                t.inspect(root)
            node.pop('IOPCITunnelled')

    def test_sibling_and_missing_root(self):
        root, d = samples()
        sibling = deepcopy(d[0])
        sibling[CHILD] = []
        root[CHILD][0][CHILD].append(sibling)
        with self.assertRaisesRegex(ValueError, 'Ambiguous PCI hop'):
            t.inspect(root)
        sibling.pop('reg')
        sibling['pcidebug'] = '0:3:0(2:4)'
        self.assertEqual(t.inspect(root)['differences'], [])
        root[t.CLASS] = 'Other'
        with self.assertRaisesRegex(ValueError, 'PCI root'):
            t.inspect(root)

    def test_refuse_ambiguous_evidence(self):
        for i, key, value in [(0,'reg',bytes(20)), (2,'reg',bytes(4)), (3,'pcidebug','bad'),
                              (2,'pcidebug','117:32:0(122:255)'), (4,'pcidebug','123:0:8'),
                              (4,'device-id',0x2421), (5,'IOObjectClass','IOService'),
                              (6,'class-code',0), (7,'device-id',b'\x23\x24'),
                              (8,'device-id',0x2425), (9,'class-code',0x0c0330)]:
            root, d = samples()
            d[i][key] = value
            with self.subTest(i=i, key=key), self.assertRaises(ValueError):
                t.inspect(root)
        for action in ('same-port', 'wrong-bus', 'wrong-wrapper', 'missing', 'extra', 'foreign'):
            root, d = samples()
            ports = d[3][CHILD][0][CHILD]
            if action == 'same-port': ports[0] = deepcopy(ports[1])
            if action == 'wrong-bus':
                del d[9]['reg']
                d[9]['pcidebug'] = '125:0:0'
            if action == 'wrong-wrapper': d[2][CHILD][0][t.CLASS] = 'Other'
            if action == 'missing': ports.pop()
            if action == 'extra': d[7][CHILD][0][CHILD].append(deepcopy(d[9]))
            if action == 'foreign': d[6][CHILD][0][CHILD], d[7][CHILD][0][CHILD] = (
                d[7][CHILD][0][CHILD], d[6][CHILD][0][CHILD])
            with self.subTest(action=action), self.assertRaises(ValueError):
                t.inspect(root)

    def test_resource_rejection(self):
        for case in range(8):
            root, d = samples()
            if case == 0: d[4]['ranges'] = d[5]['ranges']
            if case == 1: d[4]['pcidebug'] = '123:0:0(190:255)'
            if case == 2: d[5]['ranges'] = d[5]['ranges'][:-1]
            if case == 3: d[8]['assigned-addresses'] = bytes(20)
            if case == 4:
                raw = bytearray(d[9]['assigned-addresses'])
                raw[28:32] = raw[8:12]
                d[9]['assigned-addresses'] = bytes(raw)
            if case == 5: d[4]['ranges'] = d[0]['ranges']
            if case == 6:
                raw = bytearray(d[2]['ranges'])
                raw[20] ^= 1
                d[2]['ranges'] = bytes(raw)
            if case == 7: d[4]['ranges'] = bytes(96)
            with self.subTest(case=case):
                result = t.inspect(root)
                self.assertIn('allocation', result['differences'])
                self.assertIsNotNone(result['allocation_error'])
                self.assertIsNone(result['external_windows'])

    def test_insufficient_reference_evidence(self):
        for i, key, val, reason in [(3, oc.TAG, 1, 'conflicting-marker'),
                                    (1, 'PCI-Thunderbolt', b'\x01', 'conflicting-marker'),
                                    (9, 'acpi-path', 'unknown', 'acpi-path'),
                                    (6, 'IOPCIResourced', False, 'pci-properties'),
                                    (4, 'IOPCITunnelLinkChange', 1, 'port-role'),
                                    (7, 'IOPCIHotPlug', True, 'pci-properties'),
                                    (3, 'IOPCIHPType', 0x30, 'port-role'),
                                    (0, 'device-id', 7, 'bridge-id'),
                                    (6, 'IOPCIExpressLinkCapabilities', 0, 'capabilities')]:
            root, d = samples()
            d[i][key] = val
            self.assertIn(reason, t.inspect(root)['differences'])
            with self.assertRaisesRegex(ValueError, 'profile'):
                oc.prepare({}, registry=root)

    def test_read_only_cli(self):
        with tempfile.TemporaryDirectory() as work:
            snapshot = Path(work)/'sample.ioreg'
            config = Path(work)/'before.plist'
            root, d = moved()
            host = t.inspect(root)['opencore_path']
            for fmt in (plistlib.FMT_XML, plistlib.FMT_BINARY):
                original = plistlib.dumps(root, fmt=fmt)
                snapshot.write_bytes(original)
                cmd = [sys.executable, '-B', 'tools/topology.py', '--ioreg', snapshot]
                result = subprocess.run(cmd, capture_output=True)
                self.assertEqual(result.returncode, 1)
                self.assertEqual(json.loads(result.stdout)['opencore_path'], host)
                self.assertNotIn(b'private-fixture', result.stdout+result.stderr)
                self.assertNotIn(b'IORegistryEntryID', result.stdout)
                for path in (oc.HOST, host, host+'/Pci(0x3,0x0)'):
                    xml = plistlib.dumps({'DeviceProperties': {'Add': {path:{oc.TAG:b'\x01'}}, 'Delete':{}}})
                    config.write_bytes(xml)
                    audit = subprocess.run([sys.executable, '-B', 'tools/opencore.py', '--audit-path',
                                            '--input', config, '--ioreg', snapshot], capture_output=True)
                    self.assertEqual(audit.returncode == 0, path == host)
                    self.assertEqual(config.read_bytes(), xml)
                self.assertEqual(original, snapshot.read_bytes())
                self.assertEqual(set(Path(work).iterdir()), {snapshot, config})
            snapshot.write_bytes(b'private-fixture')
            outcome = subprocess.run(cmd, capture_output=True)
            self.assertNotEqual(outcome.returncode, 0)
            self.assertNotIn(b'private-fixture', outcome.stderr)

    def test_profile_rejection(self):
        for change in range(8):
            data = other_profile()
            if change == 0: data['firmware'] = ['IOACPIPlane:/_SB', 'BAD0']
            if change == 1: data['nhi'] = 'bad"'
            if change == 2: data['bridges'][3][4] = 114
            if change == 3: data['bridges'][2][6] = 8
            if change == 4: data['bridges'][3][2] = 0
            if change == 5: data['capabilities'].pop()
            if change == 6: data['mmio_limit'] = 'b4000000'
            if change == 7: data['bridges'][0][1] = '1b21:2421'
            with self.assertRaises(ValueError):
                bp.Profile(data)

    def test_unreviewed_layout_cannot_authorize_itself(self):
        data = other_profile()
        data.update(name=bp.REFERENCE.name, firmware=list(bp.REFERENCE.firmware), reviewed=True)
        with self.assertRaisesRegex(ValueError, 'reviewed'):
            bp.reviewed_profile(data)
        self.assertIn('reviewed=false', bp.render(bp.Profile(data)))

    def test_shorter_native_profile(self):
        profile = bp.Profile(other_profile())
        self.assertEqual(profile.path, 'PciRoot(0x9)/Pci(0x1C,0x3)/Pci(0x0,0x0)')
        with tempfile.TemporaryDirectory() as folder:
            out = Path(folder)
            subprocess.run([sys.executable, '-B', 'tools/prepare.py', out, '--mock'], check=True)
            (out/'src/Board049.hpp').write_text(bp.render(profile))
            compile_cmd = ['xcrun', 'clang++', '-std=c++17', '-Wall', '-Wextra', '-Werror',
                           '-Wno-unused-function', '-I'+folder, '-I'+str(out/'src'), '-Itests']
            denied = subprocess.run([*compile_cmd, '-DKERNEL', '-E', '-x', 'c++', out/'src/Board049.hpp'],
                                    capture_output=True)
            self.assertNotEqual(denied.returncode, 0)
            self.assertIn(b'Offline profile only', denied.stderr)
            subprocess.run([*compile_cmd, '-O1', '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                            'tests/test_other049.cpp', '-o', out/'test'], check=True)
            subprocess.run([out/'test'], check=True)


if __name__ == '__main__':
    unittest.main()
