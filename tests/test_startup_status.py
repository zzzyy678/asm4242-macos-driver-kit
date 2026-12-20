"""Synthetic reference-board observations, including a stale slot after unplug."""
from pathlib import Path
import json
import sys
import unittest
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import startup_status as s
from registry049 import live_tree


def node(name, cls='IOPCIDevice', children=(), **kw):
    return {s.NAME:name, s.CLASS:cls, s.CHILDREN:list(children), **kw}


def live_control():
    return node('controller', 'ASM4242PollControl', IORegistryEntryID=25,
        ASMPollStage='polling', ASMPollPhase=7, ASMPollTicks=125,
        ASM078State=1, ASM078Reason=0, ASM078WakeResult=0, ASM056Port=5, ASM078Port2=6,
        ASMPollRunning=0x200001, ASMPollWanted=0x200001, ASMPollFault=0,
        ASMPollInvalid=0, ASMPollStalled=0, ASMPollRejected=0, ASMPollDenied=0,
        ASM035TimerLost=0, ASM036BudgetReason=0)


class StartupTests(unittest.TestCase):
    def setUp(self):
        self.control = live_control()
        self.nhi = node('UHI0', children=[self.control, node('a', 'AppleThunderboltPCIDownAdapter'),
                        node('b', 'AppleThunderboltPCIDownAdapter')], ASMNativeReady=True, IORegistryEntryID=10)
        self.p1, self.p2 = [node('U4P'+str(i), **{'Thunderbolt Entry ID':i+5}) for i in range(2)]
        self.root, self.bus = live_tree([self.p1, self.p2], self.nhi)

    def sample(self):
        return s.inspect('0.4.7', self.root)

    def test_pci_identity_over_names(self):
        for entry in s.walk(self.root):
            entry[s.NAME] = 'renamed'
        self.bus[s.CHILDREN].reverse()
        self.assertEqual(self.sample()['state'], 'polling')
        usb = s.topology.functions(self.root)[1][0]
        old = self.sample()
        usb[s.ENTRY] += 500
        self.control['ASMPollTicks'] += 1
        self.assertEqual(s.compare(old, self.sample())['state'], 'unstable')
        usb[s.ENTRY] = self.nhi[s.ENTRY]
        self.assertEqual(self.sample()['state'], 'check-failed')
        usb[s.ENTRY] = 108
        self.nhi['device-id'] = 0x2426
        self.assertEqual(self.sample()['state'], 'incomplete')

    def test_module(self):
        self.assertEqual(s.inspect(None, {})['state'], 'module-missing')
        self.assertEqual(s.inspect('0.4.4', self.root)['state'], 'other-version')

    def test_no_handoff(self):
        self.nhi[s.CHILDREN] = []
        self.nhi.pop('ASMNativeReady')
        self.p2.update(IOPCIExpressSlotStatus=64, IOPCIExpressLinkStatus=0x3011)
        self.assertEqual(self.sample()['state'], 'controller-absent')
        self.assertEqual(self.sample()['nonempty_snapshots'], [2])

    def test_same_controller_required(self):
        a = self.sample()
        self.assertEqual(s.compare(a, self.sample())['state'], 'unstable')
        self.control['ASMPollTicks'] += 1
        self.assertEqual(s.compare(a, self.sample())['state'], 'ready')
        self.control[s.ENTRY] += 1
        self.assertEqual(s.compare(a, self.sample())['state'], 'unstable')

    def test_diagnostic_version(self):
        a = s.inspect('0.4.8d1', self.root)
        self.control['ASMPollTicks'] += 1
        self.assertEqual(s.compare(a, s.inspect('0.4.8d1', self.root))['state'], 'ready')
        self.assertEqual(s.compare(a, self.sample())['state'], 'unstable')
        self.assertEqual(s.inspect('0.4.8', self.root)['state'], 'other-version')

    def test_missing_or_failed(self):
        for key in ('ASM078State', 'ASM078Reason', 'ASMPollFault', 'ASM078WakeResult',
                    'ASMPollRunning', 'ASM078Port2', 'ASMPollStage', 'ASMPollTicks'):
            old = self.control.pop(key)
            self.assertNotEqual(self.sample()['state'], 'polling')
            self.control[key] = old
        self.control['ASM078State'] = 6
        self.assertEqual(self.sample()['state'], 'check-failed')

    def test_ports(self):
        self.p1['Thunderbolt Entry ID'] = 6
        self.assertEqual(self.sample()['state'], 'check-failed')
        self.p1['Thunderbolt Entry ID'] = 5
        self.nhi[s.CHILDREN].pop()
        self.assertEqual(self.sample()['state'], 'check-failed')


class NoControllerTests(unittest.TestCase):
    def setUp(self):
        self.ports = [node('U4P'+str(i), children=[
            node('b', 'IOPCI2PCIBridge', IORegistryEntryID=10+i)],
            IORegistryEntryID=20+i, IOPCIExpressSlotStatus=0, IOPCIExpressLinkStatus=0x1011)
            for i in range(2)]
        self.nhi = node('UHI0', IORegistryEntryID=30)
        self.root, self.bus = live_tree(self.ports, self.nhi)

    def attach(self, index):
        port = self.ports[index]
        port.update(IOPCIOnline=True, IOPCIExpressSlotStatus=64, IOPCIExpressLinkStatus=0x3011)
        offset = 1000000 + 100 * index
        def make(delta, cls, *children):
            return node('private-name', cls, children, IORegistryEntryID=offset+delta)
        parts = [make(7, 'IOMedia'), make(8, 'IOMedia')]
        media = make(6, 'IOMedia', *parts)
        media.update({'BSD Name':'disk123', 'Serial Number':'private-serial'})
        ctl = make(4, 'IONVMeController', make(5, 'IOBlockStorageDriver', media))
        endpoint = make(3, 'IOPCIDevice', ctl)
        tunnel = make(1, 'IOPCIDevice', make(2, 'IOPCI2PCIBridge', endpoint))
        tunnel['IOPCITunnelled'] = endpoint['IOPCITunnelled'] = True
        port[s.CHILDREN][0][s.CHILDREN] = [tunnel]
        return tunnel, endpoint, ctl, media

    def sample(self, version='0.4.7'):
        return s.inspect(version, self.root)

    def labels(self, previous=None):
        out = s.compare(previous or self.sample(), self.sample())
        self.assertEqual(out['state'], 'controller-absent')
        return out['port_evidence']

    def add_control(self):
        ctrl = live_control()
        ctrl.update(ASM048BootTunnels=2, ASM048BootVacant=2, ASM048BootReprobed=0,
                    ASM048BootProbes1=0, ASM048BootProbes2=0, ASM080Writes=0)
        self.nhi['ASMNativeReady'] = True
        self.nhi[s.CHILDREN] = [ctrl, node('a', 'AppleThunderboltPCIDownAdapter'),
                              node('b', 'AppleThunderboltPCIDownAdapter')]
        for i, port in enumerate(self.ports):
            port['Thunderbolt Entry ID'] = i+5
        return ctrl

    def test_live_replug_evidence(self):
        ctrl = self.add_control()
        self.ports[1].update(IOPCIExpressSlotStatus=64, IOPCIExpressLinkStatus=0x3011)
        def pair():
            previous = self.sample('0.4.8d9')
            ctrl['ASMPollTicks'] += 10
            return s.compare(previous, self.sample('0.4.8d9'))
        out = pair()
        self.assertEqual(out['state'], 'ready')
        self.assertEqual(out['boot_replug']['attempts'], [0, 0])
        self.assertEqual(out['port_evidence'][1], 'occupied-no-media')
        ctrl.update(ASM048BootProbes2=1, ASM048BootReprobed=2, ASM080Writes=1)
        self.assertEqual(pair()['port_evidence'][1], 'occupied-no-media')
        self.attach(1)
        out = pair()
        self.assertEqual(out['port_evidence'][1], 'tunneled-nvme-media')
        self.assertEqual(out['boot_replug'], dict(boot_mask=2, vacant_mask=2, accepted_mask=2,
                                                    attempts=[0, 1], link_writes=1))
        for secret in ('disk123', 'private-', '100010', 'IORegistryEntryID'):
            self.assertNotIn(secret, json.dumps(out))
        previous = self.sample('0.4.8d9')
        ctrl[s.ENTRY] += 1
        self.assertEqual(s.compare(previous, self.sample('0.4.8d9'))['port_evidence'], ['uncertain']*2)

    def test_live_replug_refused(self):
        ctrl = self.add_control()
        ctrl.update(ASM048BootProbes2=1, ASM078State=6, ASM078Reason=12)
        failed = self.sample('0.4.8d9')
        self.assertEqual(failed['state'], 'check-failed')
        self.assertEqual(failed['boot_replug']['attempts'], [0, 1])
        self.assertEqual(failed['boot_replug']['accepted_mask'], 0)
        self.assertNotIn('boot_replug', self.sample('0.4.8d8'))

    def test_l1_replug(self):
        ctrl = self.add_control()
        ctrl.update(ASM048BootProbes2=1, ASM048BootReprobed=2, ASM080Writes=1)
        self.attach(1)
        before = self.sample('0.4.8d10')
        ctrl['ASMPollTicks'] += 10
        result = s.compare(before, self.sample('0.4.8d10'))
        self.assertEqual(result['state'], 'ready')
        self.assertEqual(result['port_evidence'][1], 'tunneled-nvme-media')
        self.assertEqual(result['boot_replug']['attempts'], [0, 1])

    def test_live_media_with_cached_empty_port(self):
        ctrl = self.add_control()
        tunnel, _, _, _ = self.attach(1)
        port = self.ports[1]
        port.update(IOPCIExpressSlotStatus=0, IOPCIExpressLinkStatus=0x1011)
        def pair(version='0.4.8d10'):
            before = self.sample(version)
            ctrl['ASMPollTicks'] += 10
            return s.compare(before, self.sample(version))['port_evidence'][1]
        self.assertEqual(pair(), 'tunneled-nvme-media-cached-empty')
        self.assertEqual(pair('0.4.8d9'), 'uncertain')
        for version in ('0.4.9d1', '0.4.9d2', '0.4.9d3'):
            self.assertEqual(pair(version), 'tunneled-nvme-media-cached-empty')
        for value in (None, False):
            port['IOPCIOnline'] = value
            self.assertEqual(pair(), 'uncertain')
        port['IOPCIOnline'] = True
        tunnel['IOPCITunnelled'] = False
        self.assertEqual(pair(), 'uncertain')

    def test_invalid_replug_counters(self):
        ctrl = self.add_control()
        for key, value in [('ASM048BootVacant', 1), ('ASM048BootReprobed', 2),
                           ('ASM048BootTunnels', 4), ('ASM048BootProbes2', False),
                           ('ASM048BootProbes1', 1), ('ASM080Writes', 2**32),
                           ('ASM048BootProbes2', -1), ('ASM048BootVacant', None)]:
            old = ctrl[key]
            ctrl[key] = value
            self.assertIsNone(self.sample('0.4.8d9')['boot_replug'])
            ctrl[key] = old

    def test_same_path_and_redaction(self):
        _, _, _, media = self.attach(1)
        for version in s.VERSIONS:
            first = self.sample(version)
            media[s.CHILDREN].reverse()
            out = s.compare(first, self.sample(version))
            self.assertEqual(out, dict(module=version, native=False, state='controller-absent',
                nonempty_snapshots=[2], port_evidence=['no-occupancy-evidence', 'tunneled-nvme-media']))
            for secret in ('disk123', 'private-', '100010', 'IORegistryEntryID'):
                self.assertNotIn(secret, json.dumps([first, out]))

    def test_both_ports(self):
        self.attach(0)
        self.attach(1)
        self.assertEqual(self.labels(), ['tunneled-nvme-media'] * 2)
        self.ports[0][s.CHILDREN][0][s.CHILDREN] = []
        self.ports[0].pop('IOPCIOnline')
        self.assertEqual(self.labels(), ['occupied-no-media', 'tunneled-nvme-media'])

    def test_other_pci_and_no_media(self):
        _, endpoint, ctl, _ = self.attach(0)
        ctl[s.CHILDREN] = []
        self.assertEqual(self.labels()[0], 'occupied-no-media')
        endpoint[s.CHILDREN] = []
        self.assertEqual(self.labels()[0], 'other-pci')
        endpoint.pop('IOPCITunnelled')
        self.assertEqual(self.labels()[0], 'other-pci')

    def test_path_required(self):
        tunnel, endpoint, ctl, media = self.attach(1)
        for p in (tunnel, endpoint):
            p['IOPCITunnelled'] = False
            self.assertEqual(self.labels()[1], 'uncertain')
            p['IOPCITunnelled'] = True
        ctl[s.CHILDREN] = []
        endpoint[s.CHILDREN].append(media)
        self.assertEqual(self.labels()[1], 'uncertain')

    def test_tunnel_depth_and_ambiguity(self):
        tunnel, endpoint, _, _ = self.attach(0)
        bridge = tunnel[s.CHILDREN][0]
        bridge[s.CLASS] = 'IOUSBHostDevice'
        self.assertEqual(self.labels()[0], 'uncertain')
        bridge[s.CLASS] = 'IOPCI2PCIBridge'
        bridge[s.CHILDREN] = [node('additional', children=[
            node('b', 'IOPCI2PCIBridge', [endpoint], IORegistryEntryID=51)],
            IORegistryEntryID=50, IOPCITunnelled=True)]
        self.assertEqual(self.labels()[0], 'tunneled-nvme-media')
        bridge[s.CHILDREN].append(node('sibling', IORegistryEntryID=52, IOPCITunnelled=True))
        self.assertEqual(self.labels()[0], 'uncertain')

    def test_session_changes(self):
        self.attach(0)
        for old in (self.sample('0.4.8d1'), s.inspect(None, {}), dict(self.sample())):
            self.assertEqual(self.labels(old), ['uncertain'] * 2)
        for entry in (self.root, self.nhi, self.bus):
            old = self.sample()
            entry[s.ENTRY] += 100
            self.assertEqual(self.labels(old), ['uncertain'] * 2)
        old = self.sample()
        self.nhi['ASMNativeReady'] = True
        self.assertEqual(self.labels(old), ['uncertain'] * 2)

    def test_changed_path_or_status(self):
        before = self.sample()
        self.attach(1)
        self.assertEqual(self.labels(before)[1], 'uncertain')
        for entry in s.walk(self.ports[1]):
            old = self.sample()
            entry[s.ENTRY] += 200
            self.assertEqual(self.labels(old), ['no-occupancy-evidence', 'uncertain'])
        old = self.sample()
        self.ports[1]['IOPCIExpressSlotStatus'] |= 8
        self.assertEqual(self.labels(old)[1], 'uncertain')

    def test_missing_and_invalid_metadata(self):
        _, endpoint, _, media = self.attach(0)
        p = self.ports[0]
        for target, key, invalid in (
                (media, s.ENTRY, endpoint[s.ENTRY]), (p, s.ENTRY, 0),
                (p, 'IOPCIOnline', 1), (p, 'IOPCIExpressSlotStatus', False),
                (p, 'IOPCIExpressSlotStatus', 0), (p, 'IOPCIExpressLinkStatus', 0x1011),
                (p, 'IOPCIExpressLinkStatus', 0xffff), (p, 'IOPCITunnelBootDefer', True),
                (endpoint, 'Terminate Reason', 0)):
            previous = target.get(key)
            target[key] = invalid
            self.assertEqual(self.labels()[0], 'uncertain')
            if previous is None:
                del target[key]
            else:
                target[key] = previous
        media.pop(s.ENTRY)
        self.assertEqual(self.labels()[0], 'uncertain')


if __name__ == '__main__':
    unittest.main()
