"""Check the redacted measurements. No hardware access or live benchmark."""
from pathlib import Path
import json

def require(ok, message):
    if not ok:
        raise ValueError(message)

def validate(data):
    for port in (1, 2):
        for phase in ('first', 'replug'):
            s = data[str(port)][phase]
            c = s['control']
            repeat = int(phase == 'replug')
            require(s['uplink'] == [f'UP{port-1}D'] and s['volumes'] == 2, 'Storage path')
            require([2*port-1, 4, 2] in s['widths'] and s['bluetooth'] == 'On', 'Lane or Bluetooth')
            for cls in ('IONVMeController', 'IOGUIDPartitionScheme', 'AppleThunderboltPCIUpAdapter'):
                require(s['classes'].count(cls) == 1, cls)
            require(c['ASM078State'] == 1 and not c['ASMPollFault'], 'Unhealthy session')
            require(c['ASM078Used'] == 1 << (port-1) and c['ASM078Offers'] == 1+repeat, 'Wrong socket')
            expected = (port, 1, 5, 0xc10, 0xc00, 0x1011, 0, 0) if repeat else (0,)*8
            keys = ('Port','Writes','Result','Before','After','Link','Slot','Pm')
            require(tuple(c['ASM080'+k] for k in keys) == expected, 'Unexpected link recovery')
    b = data['bench']
    require((b['port'], b['segment'], b['block']) == (1, 2**31, 2**22), 'Benchmark geometry')
    counts = b['counter_delta']
    require(len(b['segments']) == 6, 'Missing segments')
    for direction in ('Write', 'Read'):
        rows = [r for r in b['segments'] if r['mode'] == direction]
        require([r['part'] for r in rows] == [1, 2, 3], 'Segment order')
        for row in rows:
            require(row['seconds'] > 0 and round(b['segment']/row['seconds']/1e6, 2) == row['MBps'], 'Segment speed')
            require(row['flush'] == ('F_FULLFSYNC' if direction == 'Write' else None), 'Sync method')
        total = 3*b['segment']
        require(counts[f'Bytes ({direction})'] >= total, 'Insufficient device traffic')
        require(all(counts[f'{key} ({direction})'] == 0 for key in ('Errors','Retries')), 'Device errors')
        rate = round(total / sum(r['seconds'] for r in rows) / 1e6, 2)
        require(rate == b['total'][direction], 'Aggregate speed')
        print(f'{direction} {rate:.2f} MB/s')

if __name__ == '__main__':
    version = '0.3.18'  # Historical hardware run, separate from the package version.
    validate(json.loads(Path('tests/data', version+'.json').read_text()))
