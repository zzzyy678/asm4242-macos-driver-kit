"""Read two fresh ASM034Flow publications. Does not send packets or change hardware."""
import json
import plistlib
import struct
import subprocess
import sys
import time

from flow034 import compare, status, require

LIMIT_NS = 1_000_000_000
RAW_MODE = 1 << 30
WAIT = struct.Struct('<7Q')
RINGS = struct.Struct('<21Q')


def ring_starts(raw, snap):
    require(type(raw) is bytes and len(raw) == RINGS.size, 'ring record length')
    tick, total, resets, failed, posts, steps, single, *fields = RINGS.unpack(raw)
    require(tick == snap['tick'] and 2 <= total <= 0xffffffff, 'ring publication')
    require(not failed and resets < total, 'receive reset')
    require(single <= min(posts, steps), 'submission counters')
    starts = {}
    for name, offset in (('tx', 0), ('rx', 7)):
        order, hop, life, requested, actual, before, pdf = fields[offset:offset+7]
        ring = snap[name]
        require(0 < order <= total and hop == ring['hop'] and 0 < life <= ring['epoch'],
                'ring identity')
        require(requested == ring['asked'] and actual == requested == ring['options'],
                'ring start control')
        require(before < ring['depth'] and pdf <= 0xffffffff and
                (name == 'rx' or not (before or pdf)), 'initial posting')
        starts[name] = dict(order=order, lifetime=life, preposted=before, pdf=f'0x{pdf:08x}')
    require(starts['tx']['order'] != starts['rx']['order'] and
            max(item['order'] for item in starts.values()) == total, 'ring order')
    return dict(starts=starts, rx_resets=resets, tx_posts=posts, tx_steps=steps, tx_single=single)


def wait_start(raw, snap):
    """The producer shadow records cursor writes only, never packet boundaries."""
    require(type(raw) is bytes and len(raw) == WAIT.size, 'wait record length')
    tick, epoch, since, device, posted, previous, count = WAIT.unpack(raw)
    tx = snap['tx']
    require(tick == snap['tick'], 'wait publication changed')
    if not tx['waiting']:
        require(not any((epoch, since, device, posted, previous, count)), 'stale wait')
        return None
    require(epoch == tx['epoch'] and since == tx['deviceSince'] and device == tx['device'],
            'wait identity')
    depth = tx['depth']
    require(count in (1, 2) and posted < depth and previous < depth and
            (count == 2 or previous == 0), 'producer shadow')
    waiting = (posted - device) % depth
    require(0 < waiting <= tx['waiting'], 'inconsistent wait start')
    return dict(device=device, posted=posted, waiting=waiting,
                previous=previous if count == 2 else None,
                last_advance=(posted - previous) % depth if count == 2 else None)


def sample(properties):
    """Reject stale or inconsistent reports, including old rings left after detach."""
    require(properties.get("ASMPollStage") == "polling" and
            properties.get("ASMPollPhase") == 7, "controller is not polling")
    for key in ("ASMPollFault", "ASMPollInvalid", "ASMPollDenied", "ASMPollRejected",
                "ASM035TimerLost", "ASMPollStalled"):
        require(properties.get(key) == 0, key)
    snap = status(properties, active=True)
    require(bin(snap["selected"]).count("1") == 4, "need exactly one peer")
    require(not properties.get('ASM042TxWaitLost', 0), 'lost wait publication')
    if 'ASM042TxWait' in properties:
        snap['wait_start'] = wait_start(properties['ASM042TxWait'], snap)
    require(not properties.get('ASM043RingsLost', 0), 'lost ring publication')
    if 'ASM043Rings' in properties:
        snap['rings'] = ring_starts(properties['ASM043Rings'], snap)
    return snap


def ring_settings(tx, rx):
    """Interpret local USB4 ring controls only. Peer capabilities are not in ASM034Flow."""
    issues = []
    for name, ring in (("tx", tx), ("rx", rx)):
        if ring["options"] != ring["asked"]:
            issues.append(name + "-options-mismatch")
        # AppleThunderboltIP uses frame mode. Raw mode is valid for other paths.
        if ring["options"] & RAW_MODE:
            issues.append(name + "-raw-mode")

    # USB4 v2 table 12-26. The RX pairing targets a transmit hop.
    # On 25G241 Apple also enables RX with fallback pair 2 when TX E2E
    # is off. This observation alone does not identify the boot arguments.
    if not rx["e2e"]:
        mode = "tx-only" if tx["e2e"] else "disabled"
    elif not 1 <= rx["pair"] <= 20:
        mode = "invalid-pair"
        issues.append("rx-pair-out-of-range")
    elif not tx["e2e"]:
        mode = "rx-only-fallback-2" if rx["pair"] == 2 else "rx-only"
    elif rx["pair"] != tx["hop"]:
        mode = "pair-mismatch"
        issues.append("rx-tx-hop-mismatch")
    else:
        mode = "paired"
    return mode, issues


def ring_report(ring, *fields):
    return dict(hop=ring["hop"], epoch=ring["epoch"], depth=ring["depth"],
                e2e=ring["e2e"], askedE2E=ring["askedE2E"],
                options=f"0x{ring['options']:08x}", asked=f"0x{ring['asked']:08x}",
                rawMode=bool(ring["options"] & RAW_MODE), deviceSteps=ring["deviceSteps"],
                **{key: ring[key] for key in fields})


def classify(first, last):
    delta = compare(first, last)
    require(delta["ticks"] > 0 and delta["ns"] > 0, "waiting for next publication")
    require((first["multiple"], first["skipped"]) == (last["multiple"], last["skipped"]),
            "incomplete sampling")
    for direction in ("tx", "rx"):
        a, b = first[direction], last[direction]
        require(delta[direction] and delta[direction]["samples"] == delta["ticks"],
                "ring changed or sampling interrupted")
        require(a["options"] == b["options"] and a["asked"] == b["asked"], "options changed")
    t, r = last["tx"], last["rx"]
    require(('wait_start' in first) == ('wait_start' in last), 'wait availability changed')
    if t['deviceSince'] and t['deviceSince'] == first['tx']['deviceSince']:
        require(first.get('wait_start') == last.get('wait_start'), 'changing wait record')
    mode, issues = ring_settings(t, r)
    require(('rings' in first) == ('rings' in last), 'ring availability changed')
    if 'rings' in last:
        a, b = first['rings'], last['rings']
        require(a['starts'] == b['starts'] and a['rx_resets'] == b['rx_resets'],
                'ring restarts')
        require(all(b[k] >= a[k] for k in ('tx_posts', 'tx_steps', 'tx_single')),
                'submission counters decreased')
    # Use the sampler's continuous pending interval, not elapsed wall time or
    # the lifetime maximum. Two identical IORegistry reads are not evidence.
    for ring, key, label in ((t, "device", "tx-device-wait"),
                             (t, "software", "tx-reclaim-wait"),
                             (t, "prepare", "tx-submit-wait"),
                             (r, "prepare", "rx-no-buffers")):
        if ring[key + "Age"] >= LIMIT_NS and ring[key + "Since"] <= first["ns"]:
            issues.append(label)
    return {
        "issues": issues,
        "flow_control": mode,
        "interval_ms": round(delta["ns"] / 1e6, 2),
        "mean_poll_us": round(delta["ns"] / delta["ticks"] / 1e3, 2),
        "tx": dict(ring_report(t, "postSteps", "retiredSteps", "waiting", "done", "unposted", "deviceAge"),
                   wait_start=last.get("wait_start")),
        "rx": dict(ring_report(r, "room"),
                   pair=r["pair"] if r["e2e"] else None,
                   askedPair=r["askedPair"] if r["askedE2E"] else None),
        "tx_progress": delta["tx"]["deviceSteps"],
        "rx_progress": delta["rx"]["deviceSteps"],
        **({"rings": last["rings"]} if "rings" in last else {}),
    }


def read():
    raw = subprocess.check_output(["/usr/sbin/ioreg", "-r", "-a", "-l", "-d", "1",
                                   "-c", "ASM4242PollControl"], timeout=3)
    controller, = plistlib.loads(raw)
    return controller["IORegistryEntryID"], sample(controller)


def observe(reader=read, pause=time.sleep):
    owner, before = reader()
    for _ in range(8):
        pause(0.25)
        current, after = reader()
        require(owner == current, "controller changed")
        if before["tick"] != after["tick"]:
            return classify(before, after)
        require(before == after, "inconsistent publication")
    raise ValueError("no new publication")


if __name__ == "__main__":
    try:
        result = observe()
    except (KeyError, ValueError, TypeError, OSError, subprocess.SubprocessError) as error:
        sys.exit("No reliable observation: " + str(error))
    print(json.dumps(result, indent=2))
    sys.exit(2 if result["issues"] else 0)
