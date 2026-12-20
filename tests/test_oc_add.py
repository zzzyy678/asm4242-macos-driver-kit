"""Exercise the Kernel/Add transformation with synthetic in-memory plists only."""
from copy import deepcopy
from pathlib import Path
import plistlib
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from oc_add import apply


def entry(name, executable='', **fields):
    row = dict(Arch='Any', BundlePath=name, Comment='Keep this note', Enabled=True,
               ExecutablePath=executable, MinKernel='', MaxKernel='',
               PlistPath='Contents/Info.plist')
    row.update(fields)
    return row


def config(*rows):
    return {'Kernel': {'Add': list(rows), 'Patch': [{'Enabled': False}]},
            'DeviceProperties': {'Add': {}}, 'Misc': {'Boot': {'Timeout': 5}}}


driver = entry('ASM4242CM.kext', 'Contents/MacOS/ASM4242CM', Enabled=False)
legacy = entry('USBMap-UXHC.kext')
probe = entry('ASM4242Probe.kext', 'Contents/MacOS/ASM4242Probe', Enabled=False)
fallback = entry('ASM4242XHCIGeneric.kext')
xh00 = entry('USBPorts.kext', Comment='XH00')
plugin = entry('Other.kext/Contents/PlugIns/Plugin.kext', 'Contents/MacOS/Plugin')
expected = dict(driver, Enabled=True, Arch='x86_64', MinKernel='25.0.0', MaxKernel='25.99.99')


class KernelAdd(unittest.TestCase):
    def check_success(self, base, wanted):
        actual = deepcopy(base)
        apply(actual)
        self.assertEqual(actual, wanted)
        first = plistlib.dumps(actual, sort_keys=False)
        apply(actual)
        self.assertEqual(plistlib.dumps(actual, sort_keys=False), first)

    def reject(self, candidate):
        before = deepcopy(candidate)
        with self.assertRaises(ValueError) as error:
            apply(candidate)
        self.assertEqual(candidate, before)
        self.assertNotIn('PrivateMarker', str(error.exception))

    def test_empty(self):
        self.check_success(config(), config(dict(expected, Comment='ASM4242CM')))

    def test_tahoe_range(self):
        old = dict(driver, MinKernel='25.6.0', MaxKernel='25.6.0', Enabled=True)
        self.check_success(config(old, plugin), config(expected, plugin))
        low, high = (tuple(map(int, expected[k].split('.'))) for k in ('MinKernel', 'MaxKernel'))
        for kernel in ((24, 6, 0), (25, 0, 0), (25, 1, 1), (25, 6, 0), (25, 99, 99), (26, 0, 0)):
            self.assertEqual(low <= kernel <= high, kernel[0] == 25)

    def test_upgrade_in_place(self):
        self.check_success(config(xh00, driver, plugin, legacy),
                           config(xh00, expected, plugin, dict(legacy, Enabled=False)))

    def test_append_and_disable_map(self):
        self.check_success(config(legacy, xh00, plugin),
                           config(dict(legacy, Enabled=False), xh00, plugin,
                                  dict(expected, Comment='ASM4242CM')))

    def test_already_disabled_map(self):
        disabled = dict(legacy, Enabled=False)
        self.check_success(config(disabled, driver, xh00), config(disabled, expected, xh00))

    def test_migrate_historical_entries(self):
        for arch in ('Any', 'x86_64'):
            old_probe = dict(probe, Arch=arch)
            for active in (True, False):
                old_xhci = dict(fallback, Arch=arch, Enabled=active)
                with self.subTest(arch=arch, active=active):
                    self.check_success(
                        config(old_probe, driver, xh00, old_xhci, legacy, plugin),
                        config(old_probe, expected, xh00, dict(old_xhci, Enabled=False),
                               dict(legacy, Enabled=False), plugin))

    def test_migrate_fallback_without_driver(self):
        self.check_success(config(fallback, xh00),
                           config(dict(fallback, Enabled=False), xh00,
                                  dict(expected, Comment='ASM4242CM')))

    def test_reject_unsafe_historical_entries(self):
        self.reject(config(legacy, driver, fallback, dict(probe, Enabled=True)))
        self.reject(config(legacy, driver, dict(probe, ExecutablePath='')))
        for row in (probe, fallback):
            for key in ('Arch', 'Enabled', 'PlistPath', 'ExecutablePath'):
                missing = row.copy()
                del missing[key]
                self.reject(config(legacy, driver, missing))
            for changed in (dict(Arch='i386'), dict(Arch=''), dict(Enabled=0),
                            dict(PlistPath='Info.plist'),
                            dict(ExecutablePath='Contents/MacOS/PrivateMarker'),
                            dict(BundlePath=row['BundlePath'].lower())):
                self.reject(config(legacy, driver, dict(row, **changed)))

    def test_duplicate_historical_entries(self):
        for row in (probe, fallback):
            self.reject(config(legacy, row, driver, dict(row, Enabled=False)))

    def test_duplicate_even_if_disabled(self):
        for row in (driver, legacy):
            self.reject(config(legacy, driver, xh00, dict(row, Enabled=False)))

    def test_ambiguous_copy(self):
        for name in ('asm4242cm.kext', 'ASM4242CM.kext ', 'ASM4242CM-old.kext',
                     'USBMap_UXHC.kext', 'usbmap-uxhc.KEXT', 'ASＭ4242CM.kext',
                     'PrivateMarker/ASM4242CM.kext', 'PrivateMarker\\USBMap-UXHC.kext'):
            with self.subTest(name=name):
                self.reject(config(legacy, driver, entry(name)))
        self.reject(config(legacy, entry('PrivateMarker.kext', 'Contents/MacOS/ASM4242CM')))
        self.reject(config(driver, entry('Other.kext', PlistPath='USBMap-UXHC.kext/Info.plist')))

    def test_wrong_layout_or_type(self):
        for row in (dict(legacy, ExecutablePath='Contents/MacOS/PrivateMarker'),
                    dict(driver, ExecutablePath=''), dict(driver, PlistPath='Info.plist'),
                    dict(legacy, PlistPath=''), dict(driver, Enabled=1),
                    dict(driver, Arch=[]), dict(legacy, Comment={}),
                    dict(xh00, PlistPath=False), dict(plugin, ExecutablePath=1)):
            self.reject(config(xh00, row))

    def test_invalid_shape(self):
        for value in (None, [], {}, {'Kernel': []}, {'Kernel': {'Add': {}}},
                      config(legacy, driver, []), config(legacy, driver, {}),
                      config(legacy, driver, {'BundlePath': 1}), config(entry(' '))):
            self.reject(value)


if __name__ == '__main__':
    unittest.main()
