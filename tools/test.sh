#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
out=$(mktemp -d "${TMPDIR:-/tmp}/asm-test.XXXXXXXX")
trap 'rm -rf "$out"' EXIT
python3 -B tools/prepare.py "$out" --mock
for mode in ordinary checked; do
    flags=(-O2)
    if [[ $mode == checked ]]; then flags=(-O1 -fsanitize=address,undefined -fno-sanitize-recover=all); fi
    xcrun clang++ -std=c++17 -Wall -Wextra -Werror -I"$out" -I"$out/src" -Itests "${flags[@]}" tests/test_kernel038.cpp -o "$out/$mode"
    mkdir "$out/$mode-data"
    "$out/$mode" "$out/$mode-data" > "$out/$mode.log"
done
cmp "$out/ordinary.log" "$out/checked.log"
cat "$out/ordinary.log"
for file in dual-a.bin dual-b.bin; do
    cmp "$out/ordinary-data/$file" "$out/checked-data/$file"
done
python3 -B tests/test_dual_wire.py "$out/ordinary-data"
python3 -B tools/test_identity.py
python3 -B tools/test_usb_map.py
python3 -B tests/test_oc_add.py
python3 -B tests/test_opencore.py
python3 -B tests/test_topology.py
python3 -B tests/test_capture_board.py
python3 -B tools/check_evidence.py
python3 -B tests/test_bridge_status.py
python3 -B tests/test_dual_status.py
python3 -B tests/test_startup_status.py
python3 -B tools/bench083.py
python3 -B tools/map079.py --help >/dev/null
xcrun clang -Wall -Wextra -Werror -O2 tools/guard081.c -framework DiskArbitration -framework IOKit -framework CoreFoundation -o "$out/filter"
"$out/filter" filter

# Invalid or missing IDs must exit before a disk approval session is created.
reject_filter_args() {
    local code=0
    "$out/filter" "$@" >/dev/null 2>&1 || code=$?
    [[ $code == 2 ]]
}
reject_filter_args
reject_filter_args --usb 0000:0001
reject_filter_args --usb 1234:zzzz
reject_filter_args --usb 1111:22222
