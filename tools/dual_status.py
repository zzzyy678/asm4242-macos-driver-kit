"""Compare current IP ring generations. No network traffic or configuration changes."""
import json
import plistlib
import struct
import subprocess
import sys
import time
from flow034 import ROW, CONTROL, CHANNELS, compare, decode, require

DATA = struct.Struct('<120Q')


def sample(p):
    require(p['ASMPollStage'] == 'polling' and p['ASMPollPhase'] == 7, 'controller state')
    for field in ('Fault', 'Invalid', 'Denied', 'Rejected', 'Stalled', 'Nested'):
        require(p['ASMPoll'+field] == 0, field)
    raw = p['ASM047Flows']
    require(not p.get('ASM047FlowsLost') and not p['ASM035TimerLost'] and
            type(raw) is bytes and len(raw) == DATA.size, 'missing publication')
    words = DATA.unpack(raw)
    ver, tick, ns, mask, current, overflow, paired, invalid = words[:8]
    require(ver == 0x04700001 and tick == p['ASMPollTicks'] and ns > 0, 'stale data')
    require(mask == p['ASMPollRunning'] == p['ASMPollWanted'] and
            (mask & CONTROL) == CONTROL and mask <= CHANNELS, 'subscription change')
    require(not overflow and not invalid and current == mask ^ CONTROL, 'incomplete observation')
    rings = {}
    observed = 0
    for i, direction in enumerate(('tx','tx','rx','rx')):
        row = words[8+28*i:36+28*i]
        if not any(row):
            continue
        require(1 <= row[0] <= 20 and row[2] == tick, 'historical or invalid ring')
        bit = 1 << (row[0] + 21*(i//2))
        require(current & bit and not observed & bit, 'ring mismatch')
        observed |= bit
        # Reuse the 034 decoder for one isolated, explicitly selected point.
        zero = (0,)*28
        payload = row+zero if i < 2 else zero+row
        snap = decode(ROW.pack(0x03400001,tick,ns,CONTROL|bit,0,0,*payload))
        point = snap[direction]
        require(point['options'] == point['asked'] and not point['options'] & 0x40000000, 'frame format')
        rings[direction,row[0]] = snap
    require(observed == current and current, 'no current rings')
    pairs = {}
    verified = 0
    for (direction, hop), snap in rings.items():
        if direction != 'rx' or not snap['rx']['e2e']:
            continue
        target = snap['rx']['pair']
        tx = rings.get(('tx',target))
        if not tx or not tx['tx']['e2e']:
            continue
        require(target not in pairs, 'ambiguous E2E binding')
        pairs[target] = hop
        verified |= (1 << target) | (1 << (hop+21))
    require(verified == paired, 'pair flags disagree')
    return tick, rings, pairs


def report(first, last):
    t0, old, pairs = first
    t1, new, final = last
    require(t1 > t0 and old.keys() == new.keys() and pairs == final, 'connection changed')
    rows = []
    for key in sorted(new):
        direction, hop = key
        p = new[key][direction]
        delta = compare(old[key],new[key])
        d = delta[direction]
        require(delta['ns'] and d and d['samples'] == delta['ticks'] and
                old[key][direction]['options'] == p['options'], 'ring changed')
        rows.append(dict(direction=direction, hop=hop, epoch=p['epoch'],
                         descriptor_progress=d['deviceSteps'], room=p['room'],
                         waiting=p['waiting'], done=p['done'], unposted=p['unposted'],
                         device_wait_ms=p['deviceAge']/1e6, software_wait_ms=p['softwareAge']/1e6))
    return dict(tx_to_rx=pairs, rings=rows)


def read():
    c, = plistlib.loads(subprocess.check_output(
        ['/usr/sbin/ioreg','-r','-a','-l','-d','1','-c','ASM4242PollControl'],timeout=4))
    return c['IORegistryEntryID'],sample(c)


if __name__ == '__main__':
    try:
        owner, first = read()
        time.sleep(1.25)
        other, last = read()
        require(owner == other, 'controller changed')
        print(json.dumps(report(first,last),indent=2))
    except (ValueError, KeyError, TypeError, OSError, subprocess.SubprocessError) as exc:
        sys.exit('Unable to compare queue samples. '+str(exc))
