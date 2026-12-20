"""Cross-plane board capture uses fake identities. No hardware access."""
from copy import deepcopy
import json
from pathlib import Path
import plistlib
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import board_profile as bp
import capture_board as cb
import topology as t
from registry049 import CHILD, planes, move_bar, service


class Capture(unittest.TestCase):
    def test_round_trip(self):
        for short in (False, True):
            root, tree, d = planes(short=short)
            other = deepcopy(root)
            d[3][CHILD][0][CHILD].reverse()
            tree[CHILD].reverse()
            result = cb.capture(root, tree, other)
            self.assertIsNotNone(result['candidate'], result.get('capture_error'))
            profile = bp.Profile(result['candidate'])
            self.assertEqual(t.inspect(other, profile=profile)['differences'], [])
            self.assertEqual(profile.path, 'PciRoot(0x9)/Pci(0x1C,0x3)/Pci(0x0,0x0)' if short else bp.REFERENCE.path)
            self.assertEqual(profile.firmware, ('',''))
            self.assertIsNone(profile.usb)
            self.assertIn('#error Offline profile only', bp.render(profile))
            with self.assertRaises(ValueError):
                bp.reviewed_profile(result['candidate'])

    def test_non_contiguous_bars(self):
        root, tree, d = planes()
        move_bar(d[8], 8, 0x8000)
        move_bar(d[9], 8, 0x40000)
        move_bar(d[9], 28, 0x60000)
        output = cb.capture(root, tree, deepcopy(root))
        self.assertIn('allocation', output['differences'])
        candidate = output['candidate']
        self.assertEqual(candidate['bar_offsets'], [['8000'],['40000','a0000']])
        profile = bp.Profile(candidate)
        self.assertEqual(profile.bars[1][2], 0xa4640000)
        self.assertEqual(profile.bars[1][7], 0xa46a0000)
        self.assertEqual(t.inspect(root, profile=profile)['differences'], [])
        for bad in ([['8001'],['0','40000']], [['0'],['40000','70000']], [['0'],['0','100000']],
                    [['100000'],['0','40000']], [['0'],['0']], [['0'],['0','40000'],['0']]):
            with self.assertRaises(ValueError):
                bp.Profile(dict(candidate, bar_offsets=bad))

    def test_unconfigured_never_authorizes(self):
        root, tree, _ = planes(table='original036')
        result = cb.capture(root, tree, deepcopy(root))
        self.assertIsNone(result['candidate'])
        self.assertIsNone(result['unconfigured']['marker'])
        self.assertIn('Insufficient', result['allocation_error'])
        self.assertEqual(result['unconfigured']['bridges'][-4][7], 0)
        with self.assertRaises(ValueError):
            bp.Profile(result['unconfigured'])

    def test_mid_sample_changes(self):
        for case in range(14):
            root, tree, d = planes()
            before = deepcopy(root)
            if case == 0: d[6][cb.ID] += 1000
            if case == 1: d[4][CHILD][0][cb.ID] += 1000
            if case == 2: d[8][cb.ID] = d[9][cb.ID]
            if case == 3: move_bar(d[8], 8, 0x8000)
            if case == 4: d[7]['IOPCIExpressLinkCapabilities'] ^= 1
            if case == 5: d[5]['IOPCIOnline'] = True
            if case == 6: d[4]['IOPCIExpressLinkStatus'] = 0x3011
            if case == 7: d[5][CHILD][0][CHILD].append(service(t.PCI, [], 700))
            if case == 8: d[4]['IOPCITunnelBootDefer'] = True
            if case == 9: d[2]['acpi-path'] += '/MALFORMED'
            if case == 10: del root['acpi-uid']
            if case == 11: root[cb.ID] += 1
            if case == 12: root[CHILD][0][cb.ID] += 2
            if case == 13: d[9]['device-id'] = 0x2425
            with self.subTest(case=case):
                self.assertIsNone(cb.capture(before, tree, root)['candidate'])

    def test_cross_plane_mismatches(self):
        for case in range(11):
            root, tree, d = planes()
            first, second = tree[CHILD]
            stub = first[CHILD][0]
            if case == 0: tree[cb.ID] += 1000
            if case == 1: second[cb.ID] = first[cb.ID]
            if case == 2: stub[cb.ID] = second[CHILD][0][cb.ID]
            if case == 3: first[CHILD] = []
            if case == 4: first[CHILD].append(service('IORegistryEntry',[],600))
            if case == 5: stub[t.CLASS] = t.PCI
            if case == 6: stub['acpi-path'] = second[CHILD][0]['acpi-path']
            if case == 7: first['acpi-path'] = 'private-fixture'
            if case == 8: stub[CHILD].append(service(t.PCI,[],600))
            if case == 9: stub['acpi-path'] += '/private-fixture'
            if case == 10: stub[cb.ID] = d[8][cb.ID]
            with self.subTest(case=case):
                result = cb.capture(root, tree, deepcopy(root))
                self.assertIsNone(result['candidate'])
                self.assertNotIn('private-fixture', json.dumps(result))

    def test_conflicting_marker_does_not_make_inventory(self):
        root, tree, d = planes('original036')
        d[4]['PCI-Thunderbolt'] = b'\x01'
        result = cb.capture(root, tree, deepcopy(root))
        self.assertIsNone(result['candidate'])
        self.assertNotIn('unconfigured', result)

    def test_cli_and_redaction(self):
        root, tree, _ = planes()
        with tempfile.TemporaryDirectory() as work:
            args = []
            for i, sample in enumerate((root,tree,root)):
                target = Path(work)/str(i)
                target.write_bytes(plistlib.dumps(sample, fmt=plistlib.FMT_BINARY if i else plistlib.FMT_XML))
                args.append(target)
            result = subprocess.run([sys.executable,'-B','tools/capture_board.py','--snapshots',*args],
                                    capture_output=True, check=True)
            data = json.loads(result.stdout)
            self.assertIsNotNone(data['candidate'])
            for secret in (b'private-fixture', b'IORegistryEntryID', b'M625', b'MacPro7,1', b'synthetic'):
                self.assertNotIn(secret, result.stdout+result.stderr)
            self.assertEqual(set(args), set(Path(work).iterdir()))


if __name__ == '__main__':
    unittest.main()
