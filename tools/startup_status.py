"""Read-only controller readiness check for the ASM4242CM reference board."""
from collections import Counter
import json
import plistlib
import re
import subprocess
import sys
import time

MODULE = 'dev.zzzyy678.ASM4242CM'
CHILDREN = 'IORegistryEntryChildren'
CLASS = 'IOObjectClass'
ENTRY = 'IORegistryEntryID'
NAME = 'IORegistryEntryName'
VERSIONS = ('0.4.7', '0.4.8d1', '0.4.8d2', '0.4.8d3', '0.4.8d5', '0.4.8d6', '0.4.8d7', '0.4.8d8', '0.4.8d9', '0.4.8d10')
REPLUG_VERSIONS = ('0.4.8d9', '0.4.8d10')


def walk(n):
    yield n
    for child in n.get(CHILDREN, []):
        yield from walk(child)


class _Observed(dict):
    """Keep per-boot registry identities out of JSON, even for a single read."""
    __slots__ = ('observations',)


def _paths(node, parents=()):
    path = parents + (node,)
    yield path
    for child in node.get(CHILDREN, []):
        yield from _paths(child, path)


def _port_sample(port, counts, occupied, live=False):
    """Record IOService ancestry. Cached presence and IOMedia say nothing about mounts."""
    slot, link, online, defer = (port.get(k) for k in (
        'IOPCIExpressSlotStatus', 'IOPCIExpressLinkStatus', 'IOPCIOnline', 'IOPCITunnelBootDefer'))
    if (any(type(v) is not int or not 0 <= v < 0xffff for v in (slot, link))
            or any(v is not None and type(v) is not bool for v in (online, defer)) or defer):
        return None
    bridges = port.get(CHILDREN, [])
    if len(bridges) != 1 or bridges[0].get(CLASS) != 'IOPCI2PCIBridge':
        return None

    # Every edge matters, including intermediate storage providers and partitions.
    # Comparing a set avoids treating sibling order as a new attachment.
    edges = set()
    pci, nvme, media = set(), [], []
    for path in _paths(port):
        n = path[-1]
        entry, cls = n.get(ENTRY), n.get(CLASS)
        if (type(entry) is not int or counts[entry] != 1 or type(cls) is not str
                or not cls or 'Terminate Reason' in n):
            return None
        parent = path[-2][ENTRY] if len(path) > 1 else None
        edges.add((parent, entry, cls, n.get('IOPCITunnelled') is True))
        if cls == 'IOPCIDevice' and n is not port:
            pci.add(entry)
        elif cls == 'IONVMeController':
            nvme.append(path)
        elif cls == 'IOMedia':
            media.append(path)

    if not pci:
        if nvme or media or bridges[0].get(CHILDREN):
            return None
        label = 'occupied-no-media' if occupied else 'no-occupancy-evidence'
    elif not nvme:
        label = 'other-pci'
    else:
        # A port that was empty at boot can keep its original slot/link
        # snapshot after a successful hotplug. Only describe the media tree
        # with an explicit online flag and the exact observed cached pair.
        cached = live and online is True and (slot, link) == (0, 0x1011) and bool(media)
        if len(nvme) != 1 or online is False or not (cached or (slot & 0x40 and link & 0x2000)):
            return None
        chain = nvme[0]
        # Match any tunnel depth, but never combine evidence from parallel branches.
        if (len(chain) != 2 * len(pci) + 2
                or any(n[CLASS] != 'IOPCI2PCIBridge' for n in chain[1:-1:2])
                or any(n[CLASS] != 'IOPCIDevice' or n.get('IOPCITunnelled') is not True
                       for n in chain[2:-1:2])
                or any(not any(n is chain[-1] for n in path) for path in media)):
            return None
        label = 'tunneled-nvme-media' if media else 'occupied-no-media'
        if cached:
            label += '-cached-empty'
    return label, (slot, link, online, defer), edges


def _replug(control):
    # Per-boot history. A probe count includes refusals, an accepted offer
    # does not certify Apple's binding, and neither proves a mounted volume.
    keys = ('ASM048BootTunnels', 'ASM048BootVacant', 'ASM048BootReprobed',
            'ASM048BootProbes1', 'ASM048BootProbes2', 'ASM080Writes')
    values = [control.get(k) for k in keys]
    if any(type(v) is not int or not 0 <= v < 2**32 for v in values):
        return None
    boot, vacant, accepted, one, two, writes = values
    attempted = int(one > 0) | (int(two > 0) << 1)
    if boot > 3 or (vacant | attempted) & ~boot or accepted & ~attempted:
        return None
    return dict(boot_mask=boot, vacant_mask=vacant, accepted_mask=accepted,
                attempts=[one, two], link_writes=writes)


def inspect(version, root):
    nodes = list(walk(root))
    result = dict(module=version, state='incomplete')
    if not version:
        return dict(result, state='module-missing')
    if version not in VERSIONS:
        return dict(result, state='other-version')
    if root.get(CLASS) != 'IOPCIDevice' or root.get(NAME) != 'U4UP':
        return result
    ports = []
    for name in ('U4P0', 'U4P1', 'UHI0'):
        matches = [n for n in nodes if n.get(CLASS) == 'IOPCIDevice' and n.get(NAME) == name]
        if len(matches) != 1:
            return result
        ports.append(matches[0])
    nhi = ports.pop()
    result['native'] = nhi.get('ASMNativeReady') is True
    services = list(walk(nhi))
    controls = [n for n in services if n.get(CLASS) == 'ASM4242PollControl']
    if not controls or version in REPLUG_VERSIONS:
        # Cached values can still indicate presence after physical removal.
        mismatch = [i for i, p in enumerate(ports, 1)
                    if p.get('IOPCIExpressSlotStatus') not in (0, None)
                    or p.get('IOPCIExpressLinkStatus') not in (0x1011, None)
                    or p.get('IOPCIOnline') or p.get('IOPCITunnelBootDefer')]
        out = _Observed(result)
        if not controls:
            out.update(state='controller-absent', nonempty_snapshots=mismatch)
        counts = Counter(n[ENTRY] for n in nodes if type(n.get(ENTRY)) is int and 0 < n[ENTRY] < 2**64)
        ancestry = next(path for path in _paths(root) if path[-1] is nhi)
        out.observations = (None, None)
        if (len(ancestry) > 2 and ancestry[1].get(CLASS) == 'IOPCI2PCIBridge'
                and all(any(child is p for child in ancestry[1].get(CHILDREN, [])) for p in ports)
                and all(type(n.get(ENTRY)) is int and counts[n[ENTRY]] == 1
                        and 'Terminate Reason' not in n for n in ancestry)):
            host = tuple((n.get(CLASS), n[ENTRY]) for n in ancestry)
            live = version == '0.4.8d10' and len(controls) == 1
            out.observations = tuple((host, _port_sample(p, counts, i in mismatch, live=live))
                                     for i, p in enumerate(ports, 1))
        if not controls:
            return out
        result = out
    if len(controls) != 1:
        return result
    p = controls[0]
    result.update(stage=p.get('ASMPollStage'), phase=p.get('ASMPollPhase'),
                  ticks=p.get('ASMPollTicks'), reason=p.get('ASM078Reason'))
    if version in REPLUG_VERSIONS:
        result['boot_replug'] = _replug(p)
    if p.get('ASMPollStage') != 'polling' or p.get('ASMPollPhase') != 7:
        return dict(result, state='not-polling')
    down = [n for n in services if n.get(CLASS) == 'AppleThunderboltPCIDownAdapter']
    refs = [p.get('ASM056Port'), p.get('ASM078Port2')]
    flags = ('ASMPollFault', 'ASMPollInvalid', 'ASMPollStalled', 'ASMPollRejected',
             'ASMPollDenied', 'ASM035TimerLost', 'ASM036BudgetReason',
             'ASM078WakeResult', 'ASM078Reason')
    if (not result['native'] or len(down) != 2 or not p.get(ENTRY)
            or not all(refs) or refs[0] == refs[1]
            or refs != [n.get('Thunderbolt Entry ID') for n in ports]
            or p.get('ASM078State') != 1 or any(p.get(k) != 0 for k in flags)
            or not p.get('ASMPollRunning') or p['ASMPollRunning'] != p.get('ASMPollWanted')
            or not isinstance(result['ticks'], int) or result['ticks'] <= 0):
        return dict(result, state='check-failed')
    result.update(state='polling', identity=(nhi.get(ENTRY), p[ENTRY], *refs))
    return result


def compare(a, b):
    out = {k:v for k,v in b.items() if k != 'identity'}
    if isinstance(b, _Observed) or b['state'] == 'controller-absent':
        # Only two matching observations from the same host can describe a port.
        evidence = ['uncertain', 'uncertain']
        if (isinstance(a, _Observed) and isinstance(b, _Observed)
                and a['state'] == b['state'] and a.get('identity') == b.get('identity')
                and a['module'] == b['module'] and a['native'] == b['native']):
            for i, (old, new) in enumerate(zip(a.observations, b.observations)):
                if new and new[1] and old == new:
                    evidence[i] = new[1][0]
        out['port_evidence'] = evidence
    if b['state'] != 'polling':
        return out
    if (a.get('module') != b['module'] or a.get('identity') != b['identity']
            or not all(b['identity']) or b['ticks'] <= a['ticks']):
        return dict(out, state='unstable')
    return dict(out, state='ready')


def read():
    def run(*cmd):
        return subprocess.check_output(cmd, timeout=12)
    text = run('/usr/bin/kmutil', 'showloaded', '--list-only').decode()
    versions = re.findall(r'(?<!\S)' + re.escape(MODULE) + r' \(([^)]+)\)', text)
    if not versions:
        return inspect(None, {})
    if len(versions) != 1:
        raise ValueError('ambiguous module')
    raw = run('/usr/sbin/ioreg', '-r', '-a', '-l', '-n', 'U4UP')
    roots = [r for r in plistlib.loads(raw) if r.get(CLASS) == 'IOPCIDevice'] if raw.strip() else []
    return inspect(versions[0], roots[0] if len(roots) == 1 else {})


if __name__ == '__main__':
    try:
        first = read()
        time.sleep(2)
        result = compare(first, read())
        print(json.dumps(result, ensure_ascii=False))
        sys.exit(0 if result['state'] == 'ready' else 1)
    except (OSError, ValueError, TypeError, plistlib.InvalidFileException, subprocess.SubprocessError) as error:
        sys.exit('Unable to verify controller readiness. ' + str(error))
