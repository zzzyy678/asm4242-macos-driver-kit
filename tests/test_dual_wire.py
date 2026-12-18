"""Compare emitted C++ mock rows with the standalone queue reader."""
from pathlib import Path
import sys
from test_dual_status import read, report, DATA

if __name__ == '__main__':
    folder = Path(sys.argv[1])
    first, last = (read(DATA.unpack((folder/name).read_bytes())) for name in ('dual-a.bin','dual-b.bin'))
    result = report(first,last)
    assert result['tx_to_rx'] == {3:11,4:12}
    progress = {(r['direction'],r['hop']): r['descriptor_progress'] for r in result['rings']}
    assert progress == {('tx',3):4094,('tx',4):0,('rx',11):2,('rx',12):0}
    print('047: C++ and Python agree on two independent paths and one stalled transmitter.')
