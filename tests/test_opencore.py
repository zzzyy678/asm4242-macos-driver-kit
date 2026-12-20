"""No system image, source EFI, or platform identifiers are needed for these tests."""
from copy import deepcopy
from hashlib import sha256
from pathlib import Path
import plistlib
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import opencore as oc
from registry049 import samples


def fixture():
    return {
        'Kernel': {'Add': [], 'Patch': [dict(Identifier=oc.OWNER, Enabled=True, Base='Other')]},
        'Misc': {'Security': {'Vault': 'Optional'}},
        'PlatformInfo': {'Automatic': True, 'Generic': {'SystemProductName': 'MacPro7,1'}},
        'DeviceProperties': {'Add': {'Other': {'Example': b'ok'}}, 'Delete': {}},
        'NVRAM': {'Test': b'untouched'}, 'ACPI': {'Test': []}, 'Booter': {'Test': True}
    }


def synthetic():
    sections = bytearray(oc.SECTIONS_SIZE)
    sections[280495:280511] = b'PCI-Thunderbolt\0'
    return bytes(sections)


class TestOpenCore(unittest.TestCase):
    def setUp(self):
        self.image = synthetic()
        self.cfg = fixture()
        # Substitute only fixture fingerprints, never real system contents.
        sections = patch.object(oc, 'SECTIONS_SHA', sha256(self.image).hexdigest())
        sections.start()
        self.addCleanup(sections.stop)
        with patch.object(oc, 'fingerprint', return_value=oc.RULE_SHA):
            example = oc.rule_from_image(self.image)
        digest = patch.object(oc, 'RULE_SHA', oc.fingerprint(example))
        digest.start()
        self.addCleanup(digest.stop)
        legacy = dict(example, MinKernel='25.6.0', MaxKernel='25.6.0')
        old_digest = patch.object(oc, 'LEGACY_RULE_SHA', oc.fingerprint(legacy))
        old_digest.start()
        self.addCleanup(old_digest.stop)

    def test_exact_delta_and_repeat(self):
        result = oc.prepare(self.cfg, b'padding'+self.image+b'end')
        self.assertEqual(self.cfg, fixture())
        self.assertEqual(result, oc.prepare(oc.parse(oc.encode(result))))
        self.assertEqual(result['DeviceProperties']['Add'].pop(oc.HOST), {oc.TAG: b'\x01'})
        self.assertEqual(result['Kernel']['Add'].pop()['BundlePath'], 'ASM4242CM.kext')
        row = result['Kernel']['Patch'].pop()
        self.assertEqual(row['Mask'].count(255), 2618)
        self.assertEqual(row['ReplaceMask'].count(255), 37)
        self.assertEqual(row['Replace'][32326:32330], (16 << 20).to_bytes(4, 'little'))
        self.assertEqual(row['Replace'][79969:79984], oc.TAG.encode())
        self.assertEqual((row['MinKernel'],row['MaxKernel']), ('25.0.0', '25.99.99'))
        self.assertEqual(result, self.cfg)

    def test_migrate_pinned_rule_and_driver(self):
        current = oc.prepare(self.cfg, self.image)
        current['Kernel']['Patch'][-1]['Comment'] += ' 25G241'
        old = deepcopy(current)
        for section in ('Add', 'Patch'):
            old['Kernel'][section][-1].update(MinKernel='25.6.0', MaxKernel='25.6.0')
        raw = oc.encode(old)
        for image in (None, self.image):
            self.assertEqual(oc.prepare(old, image), current)
            self.assertEqual(oc.encode(old), raw)
        with self.assertRaisesRegex(ValueError, 'Missing exact'):
            oc.prepare(old, self.image[:-1])

    def test_reject_modified_legacy_or_out_of_family_rule(self):
        for changes in (dict(Enabled=False), dict(MinKernel='25.0.0'),
                        dict(MaxKernel='26.0.0'), dict(MinKernel='', MaxKernel=''),
                        dict(Replace=bytes(oc.LENGTH))):
            old = oc.prepare(self.cfg, self.image)
            row = old['Kernel']['Patch'][-1]
            row.update(MinKernel='25.6.0', MaxKernel='25.6.0')
            row.update(changes)
            with self.assertRaisesRegex(ValueError, 'conflicting PCI rule'):
                oc.prepare(old)

    def test_cli_optional_build_across_tahoe(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder)/'base.plist'
            path.write_bytes(plistlib.dumps(self.cfg))
            for build in (None, '25A354', '25B1234a', '25G241', '25H1', '24G1', '26A1', '25.6.0', ''):
                args = [sys.executable, '-B', 'tools/opencore.py', '--board', 'X870-I',
                        '--input', path, '--check']
                if build is not None:
                    args += ['--build', build]
                result = subprocess.run(args, capture_output=True)
                self.assertNotEqual(result.returncode, 0)
                # The sample lacks the PCI rule. Accepted builds reach the image check.
                accepted = build in (None, '25A354', '25B1234a', '25G241', '25H1')
                self.assertIn(b'Supply --collection' if accepted else b'Expected a macOS 26', result.stderr)

    def test_refuse_wrong_or_ambiguous_image(self):
        for image in (None, b'', self.image[1:], self.image*2, b'X'+self.image[1:]):
            with self.assertRaises(ValueError):
                oc.prepare(self.cfg, image)

    def test_optional_registry_check(self):
        root, devices = samples()
        configured = oc.prepare(self.cfg, self.image, registry=root)
        self.assertEqual(configured, oc.prepare(self.cfg, self.image))
        self.assertEqual(configured, oc.prepare(configured, registry=root))
        devices[5]['ranges'] = devices[4]['ranges']
        with self.assertRaisesRegex(ValueError, 'profile'):
            oc.prepare(configured, registry=root)
        self.assertEqual(self.cfg, fixture())

    def test_missing_or_altered_pair(self):
        good = oc.prepare(self.cfg, self.image)
        for kind in range(11):
            broken = deepcopy(good)
            props = broken['DeviceProperties']['Add']
            rules = broken['Kernel']['Patch']
            if kind == 0: props.pop(oc.HOST)
            if kind == 1: rules.pop()
            if kind == 2: rules.append(rules[-1])
            if kind == 3: props[oc.HOST][oc.TAG] = 1
            if kind == 4: props[oc.HOST+'/Pci(0x0,0x0)'] = props.pop(oc.HOST)
            if kind == 5: props[oc.HOST]['PCI-Thunderbolt'] = b'\x01'
            if kind == 6: rules[-1]['Enabled'] = False
            if kind == 7: rules[-1]['Find'] = rules[-1]['Find'].hex()
            if kind == 8: rules[-1]['ReplaceMask'] = bytes(oc.LENGTH)
            if kind == 9: rules[-1]['MaxKernel'] = ''
            if kind == 10: props[oc.HOST.lower()] = {}
            with self.assertRaises(ValueError):
                oc.prepare(broken, self.image)

    def test_xml_legacy_migration(self):
        original = oc.prepare(self.cfg, self.image)
        for name in ('ASM4242XHCIGeneric.kext', 'USBMap-UXHC.kext'):
            original['Kernel']['Add'].append(dict(BundlePath=name, Arch='Any',
                Enabled=True, ExecutablePath='', PlistPath='Contents/Info.plist'))
        parsed = oc.parse(oc.encode(original))
        out = oc.prepare(parsed)
        self.assertEqual(parsed, original)
        self.assertEqual([e['Enabled'] for e in out['Kernel']['Add']], [True, False, False])
        self.assertEqual(oc.prepare(oc.parse(oc.encode(out))), out)

    def test_wrong_board_or_vault(self):
        for section, sub, key, value in (
            ('PlatformInfo', 'Generic', 'SystemProductName', 'Other'),
            ('Misc', 'Security', 'Vault', 'Secure'),
            ('DeviceProperties', 'Delete', oc.HOST, [oc.TAG])):
            config = fixture()
            config[section][sub][key] = value
            with self.assertRaises(ValueError):
                oc.prepare(config, self.image)

    def test_duplicate_and_oversize(self):
        with self.assertRaises(ValueError):
            oc.parse(b'<plist><dict><key>a</key><true/><key>a</key><false/></dict></plist>')
        with self.assertRaises(ValueError):
            oc.encode({'large': ' ' * oc.LIMIT})

    def test_cli_refuses_unverified_bytes(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            base = root / 'base.plist'
            out = root / 'proposed.plist'
            collection = root / 'fixture'
            collection.write_bytes(self.image)
            before = plistlib.dumps(self.cfg)
            base.write_bytes(before)
            proc = subprocess.run([sys.executable, '-B', 'tools/opencore.py', '--board', 'X870-I',
                                   '--build', '25G241', '--collection', collection,
                                   '--input', base, '--output', out], capture_output=True)
            self.assertNotEqual(proc.returncode, 0)
            self.assertIn(b'Missing exact', proc.stderr)
            self.assertFalse(out.exists())
            self.assertEqual(before, base.read_bytes())


if __name__ == '__main__':
    unittest.main()
