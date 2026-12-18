"""Exercise the embedded UXHC map and the actual build check without touching EFI."""
from pathlib import Path
import plistlib
import unittest
from unittest.mock import patch

from prepare import metadata


class EmbeddedUSBMap(unittest.TestCase):
    name = 'MacPro7,1-UXHC'
    source = Path('src/Info.plist')

    def setUp(self):
        self.info = plistlib.loads(self.source.read_bytes())
        self.drivers = self.info['IOKitPersonalities']
        self.map = self.drivers[self.name]

    def reject(self, reason):
        # Substitute only the main plist. Keep the independent reference unchanged.
        read = Path.read_bytes
        data = plistlib.dumps(self.info)
        with patch.object(Path, 'read_bytes', lambda path: data if path == self.source else read(path)):
            with self.assertRaisesRegex(SystemExit, reason):
                metadata()

    def test_reference_layout(self):
        metadata()
        self.assertEqual(self.map['CFBundleIdentifier'], 'com.apple.driver.AppleUSBHostMergeProperties')
        self.assertEqual(self.map['IOParentMatch'], {'IOPropertyMatch': {'IOName': 'pci1b21,2426'}})
        self.assertEqual([k for k, v in self.drivers.items() if 'IOProviderMergeProperties' in v],
                         [self.name])
        merge = self.map['IOProviderMergeProperties']
        self.assertIs(merge['kUSBMuxEnabled'], True)
        self.assertEqual(merge['port-count'], (4).to_bytes(4, 'little'))
        ports = ('SS01', 'SS02', 'HS01', 'HS02')
        self.assertEqual(set(merge['ports']), set(ports))
        for n, key in enumerate(ports, 1):
            value = n.to_bytes(4, 'little')
            self.assertEqual(merge['ports'][key], {
                'port': value, 'usb-port-number': value, 'UsbConnector': 10, 'usb-port-type': 10})

    def test_wrong_parent(self):
        for name in ('pci1022,43fc', 'pci1b21,2425', '*'):
            with self.subTest(parent=name):
                self.map['IOParentMatch']['IOPropertyMatch']['IOName'] = name
                self.reject('Unexpected USB map scope')

    def test_missing_parent(self):
        del self.map['IOParentMatch']
        self.reject('Unexpected USB map scope')

    def test_wrong_owner(self):
        self.map['CFBundleIdentifier'] = self.info['CFBundleIdentifier']
        self.reject('Unexpected owner')

    def test_duplicate_map(self):
        self.drivers['OtherMap'] = self.map
        self.reject('Unexpected driver set')

    def test_missing_map(self):
        del self.drivers[self.name]
        self.reject('Unexpected driver set')

    def test_misrouted_port(self):
        self.map['IOProviderMergeProperties']['ports']['HS01']['port'] = (13).to_bytes(4, 'little')
        self.reject('Embedded USB map differs')

    def test_wrong_plist_type(self):
        self.map['IOProviderMergeProperties']['kUSBMuxEnabled'] = 1
        self.reject('Embedded USB map differs')


if __name__ == '__main__':
    unittest.main()
