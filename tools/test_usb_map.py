"""Check generated USB wiring and the actual packaged PCI matches without EFI."""
from copy import deepcopy
import json
from pathlib import Path
import plistlib
import struct
import unittest
from unittest.mock import patch

from board_profile import Profile, REFERENCE, SOURCE, usb_map
from prepare import bundle_info, metadata


class EmbeddedUSBMap(unittest.TestCase):
    name = 'MacPro7,1-UXHC'
    source = Path('src/Info.plist')
    sample = Path('profiles/USBMap-UXHC.kext/Contents/Info.plist')

    def setUp(self):
        self.info = plistlib.loads(self.sample.read_bytes())
        self.drivers = self.info['IOKitPersonalities']
        self.map = self.drivers[self.name]

    def reject(self, reason='Embedded USB map differs', *, template=None):
        target = self.sample if template is None else self.source
        read = Path.read_bytes
        data = plistlib.dumps(self.info if template is None else template)
        with patch.object(Path, 'read_bytes', lambda path: data if path == target else read(path)):
            with self.assertRaisesRegex(SystemExit, reason):
                metadata()

    def test_reference_layout(self):
        metadata()
        self.assertEqual(self.map['CFBundleIdentifier'], 'com.apple.driver.AppleUSBHostMergeProperties')
        self.assertEqual(self.map['IOParentMatch'], {'IOPropertyMatch': {'IOName': 'pci1b21,2426'}})
        merge = self.map['IOProviderMergeProperties']
        self.assertIs(merge['kUSBMuxEnabled'], True)
        self.assertEqual(merge['port-count'], (4).to_bytes(4, 'little'))
        ports = ('SS01', 'SS02', 'HS01', 'HS02')
        self.assertEqual(set(merge['ports']), set(ports))
        for n, key in enumerate(ports, 1):
            value = n.to_bytes(4, 'little')
            self.assertEqual(merge['ports'][key], {
                'port': value, 'usb-port-number': value, 'UsbConnector': 10, 'usb-port-type': 10})

    def test_packed_matches(self):
        info = plistlib.loads(bundle_info())['IOKitPersonalities']
        self.assertEqual([k for k, v in info.items() if 'IOProviderMergeProperties' in v], [self.name])
        expected = {'pcidebug': '125:0:0', 'assigned-addresses': struct.pack('<5I', 0x827d0010, 0, 0xa4700000, 0, 0x8000)}
        for name in ('ASM4242NativeASMedia', 'ASM4242InterruptPolicy'):
            self.assertEqual(info[name]['IOPropertyMatch'], expected)
        self.map['IOParentMatch']['IOPropertyMatch'].update(expected)
        self.assertEqual(info[self.name], self.map)
        self.assertEqual(REFERENCE.usb['IOParentMatch']['IOPropertyMatch'], {'IOName':'pci1b21,2426'})
        self.assertEqual(bundle_info(), bundle_info())

    def test_wrong_parent(self):
        for name in ('pci1022,43fc', 'pci1b21,2425', '*'):
            with self.subTest(parent=name):
                self.map['IOParentMatch']['IOPropertyMatch']['IOName'] = name
                self.reject()

    def test_missing_parent(self):
        del self.map['IOParentMatch']
        self.reject()

    def test_wrong_owner(self):
        self.map['CFBundleIdentifier'] = self.info['CFBundleIdentifier']
        self.reject()

    def test_duplicate_map(self):
        self.drivers['OtherMap'] = self.map
        self.reject()
        template = plistlib.loads(self.source.read_bytes())
        template['IOKitPersonalities'][self.name] = self.map
        self.reject('Unexpected driver set', template=template)

    def test_missing_map(self):
        del self.drivers[self.name]
        self.reject()
        with patch.object(REFERENCE, 'usb', None):
            with self.assertRaisesRegex(SystemExit, 'Missing reviewed'):
                metadata()

    def test_misrouted_port(self):
        self.map['IOProviderMergeProperties']['ports']['HS01']['port'] = (13).to_bytes(4, 'little')
        self.reject()

    def test_wrong_plist_type(self):
        self.map['IOProviderMergeProperties']['kUSBMuxEnabled'] = 1
        self.reject()

    def test_foreign_pci_match(self):
        for name in ('ASM4242NativeASMedia', 'ASM4242InterruptPolicy'):
            for key, value in (('IOPCIPrimaryMatch','0x24251b21'), ('IOPropertyMatch',{}), ('IOParentMatch',{})):
                template = plistlib.loads(self.source.read_bytes())
                template['IOKitPersonalities'][name][key] = value
                self.reject('Unexpected USB controller match', template=template)

    def test_missing_and_alternative_wiring(self):
        data = json.loads(SOURCE.read_text())
        self.assertIsNone(usb_map(None))
        data['usb'] = {'model':'Example1,1', 'ports':[['SS01',2,9],['SS02',1,10],['HS01',4,9],['HS02',3,10]]}
        profile = Profile(data)
        self.assertEqual(profile.usb['model'], 'Example1,1')
        ports = profile.usb['IOProviderMergeProperties']['ports']
        self.assertEqual(ports['HS01']['port'], b'\x04\x00\x00\x00')
        self.assertEqual(ports['SS01']['UsbConnector'], 9)
        self.assertNotIn(b'Example1,1', bundle_info())

    def test_refuse_ambiguous_wiring(self):
        original = json.loads(SOURCE.read_text())['usb']
        for field, value in ((0,'SS02'), (0,'HS07'), (1,True), (1,0), (1,2), (1,5), (2,9), (2,255)):
            other = deepcopy(original)
            other['ports'][0][field] = value
            with self.assertRaises(ValueError):
                usb_map(other)


if __name__ == '__main__':
    unittest.main()
