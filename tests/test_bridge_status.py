"""Replay anonymous counters and simulate local settings and 0.4.2 telemetry."""
import copy
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from bridge_status import RINGS, WAIT, classify, observe, sample
from flow034 import ROW


def properties(row):
    return dict(ASMPollStage='polling', ASMPollPhase=7, ASMPollFault=0,
                ASMPollInvalid=0, ASMPollRejected=0, ASMPollDenied=0,
                ASM035TimerLost=0, ASMPollStalled=0, ASM034Flow=ROW.pack(*row),
                ASMPollTicks=row[1], ASMPollRunning=row[3], ASMPollWanted=row[3])


class TestBridge(unittest.TestCase):
    def setUp(self):
        self.rows = json.loads(Path(__file__).with_name('data').joinpath('bridge040.json').read_text())
        self.a, self.b, self.c = map(lambda row: sample(properties(row)), self.rows)

    def startup(self, n):
        p = properties(self.rows[n])
        f = sample(p)
        fields = [f['tick'], 2, 0, 0, 4000+n, 4119+2*n, 3400+n]
        for order, name in enumerate(('rx', 'tx'), 1):
            ring = f[name]
            fields[7:7] = [order, ring['hop'], 1, ring['asked'], ring['options'],
                           0, 0x2000c if name == 'rx' else 0]
        p['ASM043Rings'] = RINGS.pack(*fields)
        return p

    def test_field_wait_after_successful_wrap(self):
        data = Path(__file__).with_name('data') / 'bridge043.json'
        samples = [sample(dict(properties(row), ASM042TxWait=WAIT.pack(*wait),
                               ASM043Rings=RINGS.pack(*rings)))
                   for row, wait, rings in json.loads(data.read_bytes())]
        self.assertEqual([s['tx']['deviceSteps'] for s in samples],
                         [4094, 4096, 4098, 4101, 4101, 4101, 4101])
        last = samples[-1]
        self.assertEqual(last['tx']['waiting'], 47)
        self.assertEqual(last['wait_start']['waiting'], 1)
        for name in ('tx_posts', 'tx_steps', 'tx_single'):
            self.assertEqual(last['rings'][name], 4148)
        self.assertEqual(last['rings']['starts']['rx']['pdf'], '0x0002000c')
        self.assertIn('tx-device-wait', classify(samples[-2], last)['issues'])

    def test_ring_starts(self):
        report = classify(sample(self.startup(0)), sample(self.startup(1)))
        self.assertEqual(report['rings']['starts']['rx']['order'], 1)
        self.assertEqual(report['rings']['tx_steps'], 4121)
        self.assertEqual(report['issues'], ['tx-device-wait'])

    def test_reject_cross_generation(self):
        a, b = self.startup(0), self.startup(1)
        for index, value in ((0, 0), (1, 5), (3, 1), (6, 9999), (8, 0), (9, 0),
                             (11, 0), (12, 1), (13, 1), (14, 2), (18, 0), (19, 4096)):
            fields = list(RINGS.unpack(b['ASM043Rings']))
            fields[index] = value
            with self.subTest(index=index), self.assertRaises(ValueError):
                sample(dict(b, ASM043Rings=RINGS.pack(*fields)))
        for bad in (dict(b, ASM043RingsLost=1), dict(b, ASM043Rings=b''),
                    properties(self.rows[1])):
            with self.assertRaises(ValueError):
                classify(sample(a), sample(bad))
        with self.assertRaises(ValueError):
            classify(sample(a), sample(dict(b, ASM043Rings=a['ASM043Rings'])))

    def test_device_wait_is_not_reclaim(self):
        x = classify(self.a, self.b)
        self.assertEqual(x['issues'], ['tx-device-wait'])
        self.assertEqual(x['flow_control'], 'paired')
        self.assertEqual(x['tx']['hop'], x['rx']['pair'])
        self.assertEqual(x['rx']['askedPair'], 8)
        self.assertEqual(x['tx']['options'], '0x90000000')
        self.assertEqual(x['rx']['options'], '0x90008000')
        self.assertEqual(x['tx_progress'], 0)
        self.assertEqual([s['tx']['waiting'] for s in (self.a,self.b,self.c)], [19,21,61])
        self.assertEqual(x['tx']['deviceSteps'], 4100)
        self.assertEqual(x['rx']['room'], 4091)
        y = classify(self.b, self.c)
        self.assertEqual(y['issues'], ['tx-device-wait'])
        self.assertEqual(y['tx_progress'], 0)
        self.assertEqual(y['rx_progress'], 16)

    def with_options(self, tx, rx, requested_tx=None, requested_rx=None):
        # Substitute controls only. The wait in these samples belongs to the
        # original recording, not to the simulated configuration.
        reports = []
        for raw in self.rows[:2]:
            row = raw[:]
            row[6+6:6+8] = [tx, tx if requested_tx is None else requested_tx]
            row[34+6:34+8] = [rx, rx if requested_rx is None else requested_rx]
            reports.append(sample(properties(row)))
        return classify(*reports)

    def test_apple_fallback_pair(self):
        # Controls observed on 25G241 with acio=16.
        x = self.with_options(0x80000000, 0x90002000)
        self.assertEqual(x['flow_control'], 'rx-only-fallback-2')
        self.assertEqual(x['issues'], ['tx-device-wait'])
        self.assertFalse(x['tx']['e2e'])
        self.assertTrue(x['rx']['askedE2E'])
        self.assertEqual(x['rx']['askedPair'], 2)
        self.assertEqual(x['rx']['pair'], 2)

    def test_independent_directions(self):
        for tx, rx, mode in ((0x80000000, 0x90008000, 'rx-only'),
                             (0x90000000, 0x80008000, 'tx-only'),
                             (0x80000000, 0x80000000, 'disabled')):
            with self.subTest(mode=mode):
                x = self.with_options(tx, rx)
                self.assertEqual(x['flow_control'], mode)
                self.assertEqual(x['issues'], ['tx-device-wait'])
                if not x['rx']['e2e']:
                    self.assertIsNone(x['rx']['pair'])
                    self.assertIsNone(x['rx']['askedPair'])

    def test_pair_requires_valid_transmit_hop(self):
        for tx in (0x80000000, 0x90000000):
            for pair in (0, 21, 127):
                x = self.with_options(tx, 0x90000000 | pair << 12)
                self.assertIn('rx-pair-out-of-range', x['issues'])
        for pair in (1, 2, 9, 20):
            x = self.with_options(0x90000000, 0x90000000 | pair << 12)
            self.assertIn('rx-tx-hop-mismatch', x['issues'])
            self.assertIn('tx-device-wait', x['issues'])

    def test_persistent_readback_and_frame_mode_errors(self):
        x = self.with_options(0x90000000, 0x90008000,
                              requested_tx=0x80000000, requested_rx=0x90009000)
        self.assertEqual(x['rx']['askedPair'], 9)
        self.assertEqual(x['rx']['pair'], 8)
        self.assertFalse(x['tx']['askedE2E'])
        self.assertIn('rx-options-mismatch', x['issues'])
        self.assertIn('tx-options-mismatch', x['issues'])
        x = self.with_options(0xd0000000, 0xd0008000)
        self.assertIn('tx-raw-mode', x['issues'])
        self.assertIn('rx-raw-mode', x['issues'])
        self.assertTrue(x['rx']['rawMode'])

    def test_duplicate_is_not_new_observation(self):
        with self.assertRaises(ValueError):
            observe(lambda:(7,self.a), lambda _:None)
        seq = iter([(7,self.a), (7,self.a), (7,self.b)])
        self.assertEqual(observe(lambda:next(seq), lambda _:None), classify(self.a,self.b))

    def test_changed_controller(self):
        seq = iter([(7,self.a), (8,self.b)])
        with self.assertRaises(ValueError):
            observe(lambda:next(seq), lambda _:None)

    def test_discontinuous_samples(self):
        for changes in ({'multiple':1}, {'skipped':1}):
            with self.assertRaises(ValueError):
                classify(self.a, dict(self.b, **changes))
        for side in ('tx','rx'):
            for key in ('options','asked','epoch','samples'):
                b = copy.deepcopy(self.b)
                b[side][key] -= 1
                with self.assertRaises(ValueError):
                    classify(self.a,b)

    def test_bad_report(self):
        p = properties(self.rows[0])
        for k in ('ASMPollStage','ASMPollStalled','ASM035TimerLost','ASM034FlowLost',
                  'ASMPollTicks','ASMPollWanted','ASMPollRunning','ASMPollFault'):
            with self.assertRaises(ValueError):
                sample(dict(p, **{k:1}))
        with self.assertRaises(ValueError):
            sample(dict(p, ASM034Flow=p['ASM034Flow'][:-8]))

    def test_blocked_paths(self):
        # Simulate a single outstanding unposted entry, a delayed retirement,
        # or no published receive buffers. Preserve cursor accounting.
        for label in ("tx-submit-wait", "tx-reclaim-wait", "rx-no-buffers"):
            samples = []
            for original in self.rows[:2]:
                row = original[:]
                t, r = 6, 34
                watch = row[t+22:t+24]
                if label == "tx-submit-wait":
                    row[t+14] += 1
                    row[t+18] -= 1
                    row[t+21] = 1
                    row[t+26:t+28] = watch
                if label == "tx-reclaim-wait":
                    row[t+15] -= 1
                    row[t+16] -= 1
                    row[t+18] -= 1
                    row[t+20] = 1
                    row[t+24:t+26] = watch
                if label == "rx-no-buffers":
                    row[r+9] = (row[r+9] & 65535) * 65537
                    row[r+10:r+12] = row[r+12:r+14]
                    row[r+18] = 0
                    row[r+26:r+28] = watch
                samples.append(sample(properties(row)))
            self.assertIn(label, classify(*samples)['issues'])

    def test_recovered_wait_does_not_use_maximum(self):
        row = self.rows[1]
        # A new TX cursor followed by complete retirement in the same interval.
        i = 6
        row[i+9] = (25 << 16) | 25
        row[i+10] = row[i+16] = 4121
        row[i+15] = 25
        row[i+18] = 4095
        row[i+19] = row[i+22] = 0
        b = sample(properties(row))
        self.assertGreater(b['tx']['deviceLongest'], 1_000_000_000)
        self.assertEqual(classify(self.a,b)['issues'], [])


class TestBridge041(unittest.TestCase):
    def setUp(self):
        path = Path(__file__).with_name('data') / 'bridge041.json'
        rows = json.loads(path.read_text())
        self.frames = [sample(properties(row)) for row in rows]

    def test_wrap_then_two_more_completed_entries(self):
        a, b, c = self.frames[:3]
        self.assertEqual([f['tx']['device'] for f in (a, b, c)], [4095, 1, 3])
        self.assertEqual([f['tx']['deviceWraps'] for f in (a, b, c)], [0, 1, 1])
        for start, end in ((a, b), (b, c)):
            report = classify(start, end)
            self.assertEqual(report['issues'], [])
            self.assertEqual(report['tx_progress'], 2)
            self.assertEqual(report['tx']['waiting'], 0)
            self.assertEqual(report['tx']['retiredSteps'], report['tx']['postSteps'])

    def test_single_pending_entry_persists_while_rx_advances(self):
        clean, first, second, third, last = self.frames[2:]
        initial = classify(clean, first)
        self.assertEqual(initial['issues'], [])
        self.assertEqual(initial['tx_progress'], 1)
        self.assertEqual(initial['tx']['postSteps'] - clean['tx']['postSteps'], 2)
        self.assertLess(initial['tx']['deviceAge'], 1_000_000_000)
        for a, b in ((first, second), (second, third), (third, last)):
            report = classify(a, b)
            self.assertEqual(report['issues'], ['tx-device-wait'])
            self.assertEqual(report['flow_control'], 'paired')
            self.assertEqual(report['tx_progress'], 0)
            tx = report['tx']
            self.assertEqual((tx['deviceSteps'], tx['retiredSteps']), (4100, 4100))
            self.assertEqual((tx['done'], tx['unposted']), (0, 0))
        self.assertEqual([f['tx']['waiting'] for f in self.frames[3:]], [1, 1, 1, 37])
        self.assertEqual(classify(first, last)['rx_progress'], 20)
        self.assertGreater(last['tx']['deviceAge'], 127_000_000_000)

    def test_single_post_after_wrap_without_aggregation(self):
        # Separate boot. Do not splice this run onto the aggregated trace.
        path = Path(__file__).with_name('data') / 'bridge041_legacy.json'
        frames = [sample(properties(row)) for row in json.loads(path.read_text())]
        self.assertEqual([f['tx']['deviceSteps'] for f in frames[:4]], [4096, 4097, 4098, 4099])
        for a, b in zip(frames[:3], frames[1:4]):
            report = classify(a, b)
            self.assertEqual((report['issues'], report['tx_progress']), ([], 1))
            tx = report['tx']
            self.assertEqual((tx['postSteps'], tx['retiredSteps']), (tx['deviceSteps'],) * 2)
        clean, first, probe, second, last = frames[3:]
        initial = classify(clean, first)
        self.assertEqual((initial['issues'], initial['tx_progress']), ([], 0))
        self.assertEqual(initial['tx']['postSteps'] - clean['tx']['postSteps'], 1)
        self.assertLess(initial['tx']['deviceAge'], 1_000_000_000)
        self.assertEqual(first['tx']['room'], 4094)
        self.assertEqual([f['tx']['waiting'] for f in frames[4:]], [1, 2, 3, 10])
        for a, b in ((first, probe), (probe, second), (second, last)):
            report = classify(a, b)
            self.assertEqual(report['issues'], ['tx-device-wait'])
            self.assertEqual(report['flow_control'], 'paired')
            self.assertEqual(report['tx_progress'], 0)
            tx = report['tx']
            self.assertEqual((tx['deviceSteps'], tx['retiredSteps']), (4099, 4099))
            self.assertEqual((tx['done'], tx['unposted']), (0, 0))
            self.assertIsNone(tx['wait_start'])
        self.assertGreater(last['tx']['deviceAge'], 34_000_000_000)


class TestBridge042(unittest.TestCase):
    def test_recorded_wait_across_background_posts(self):
        path = Path(__file__).with_name('data') / 'bridge042.json'
        frames = [sample(dict(properties(row), ASM042TxWait=WAIT.pack(*wait)))
                  for row, wait in json.loads(path.read_text())]
        before, clean, first, probe1, probe2, last = frames
        self.assertEqual(classify(before, clean)['tx_progress'], 2)
        self.assertEqual(clean['tx']['deviceSteps'], 4097)
        self.assertIsNone(clean['wait_start'])
        initial = classify(clean, first)
        self.assertEqual((initial['issues'], initial['tx_progress']), ([], 3))
        # The interval covers four entries. The last producer update
        # advanced by just one. Neither count identifies the UDP packet.
        self.assertEqual(initial['tx']['postSteps'] - clean['tx']['postSteps'], 4)
        self.assertEqual([v['tx']['waiting'] for v in frames[2:]], [1, 3, 5, 15])
        expected = dict(previous=4, device=4, posted=5, last_advance=1, waiting=1)
        self.assertEqual(initial['tx']['wait_start'], expected)
        for end in (probe1, probe2, last):
            report = classify(first, end)
            self.assertEqual(report['issues'], ['tx-device-wait'])
            self.assertEqual(report['tx_progress'], 0)
            tx = report['tx']
            self.assertEqual((tx['deviceSteps'], tx['retiredSteps']), (4100, 4100))
            self.assertEqual(tx['wait_start'], expected)
            self.assertEqual((tx['done'], tx['unposted']), (0, 0))
        self.assertEqual(classify(first, last)['rx_progress'], 6)
        self.assertGreater(last['tx']['deviceAge'], 79_000_000_000)


class TestWait042(unittest.TestCase):
    """Producer history is simulated. It was not captured by version 0.4.1."""
    def setUp(self):
        path = Path(__file__).with_name('data') / 'bridge041.json'
        self.rows = json.loads(path.read_text())

    def simulated(self, index, prior=4):
        p = properties(self.rows[index])
        f = sample(p)
        t = f['tx']
        parts = [t['epoch'], t['deviceSince'], 4, 5, prior, 2] if t['waiting'] else [0]*6
        p['ASM042TxWait'] = WAIT.pack(f['tick'], *parts)
        return p

    def test_first_wait_survives_later_posts(self):
        self.assertIsNone(sample(self.simulated(2))['wait_start'])
        for prior, advance in ((3, 2), (4, 1), (5, 0), (4095, 6)):
            first, last = (sample(self.simulated(i, prior)) for i in (3, -1))
            report = classify(first, last)
            self.assertEqual(report['issues'], ['tx-device-wait'])
            self.assertEqual(report['tx']['waiting'], 37)
            self.assertEqual(report['tx']['wait_start'], dict(
                device=4, posted=5, waiting=1, previous=prior, last_advance=advance))

    def test_reject_torn_and_impossible_records(self):
        p = self.simulated(3)
        raw = p['ASM042TxWait']
        for field, val in enumerate((0, 0, 0, 3, 6, 4096, 3)):
            data = list(WAIT.unpack(raw))
            data[field] = val
            with self.assertRaises(ValueError):
                sample(dict(p, ASM042TxWait=WAIT.pack(*data)))
        for changes in ({'ASM042TxWaitLost': 1}, {'ASM042TxWait': raw[:-1]},
                        {'ASM042TxWait': WAIT.pack(p['ASMPollTicks'], *([0]*6))}):
            with self.assertRaises(ValueError):
                sample(dict(p, **changes))
        with self.assertRaises(ValueError):
            classify(sample(p), sample(self.simulated(-1, 3)))
        with self.assertRaises(ValueError):
            classify(sample(p), sample(properties(self.rows[-1])))

    def test_no_previous_write(self):
        p = self.simulated(3)
        fields = list(WAIT.unpack(p['ASM042TxWait']))
        fields[-2:] = [0, 1]
        snap = sample(dict(p, ASM042TxWait=WAIT.pack(*fields)))
        self.assertIsNone(snap['wait_start']['previous'])
        self.assertIsNone(snap['wait_start']['last_advance'])


if __name__ == '__main__':
    unittest.main()
