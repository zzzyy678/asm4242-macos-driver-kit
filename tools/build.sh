#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
sdk=${SDKROOT:-/Library/Developer/CommandLineTools/SDKs/MacOSX26.5.sdk}
test -d "$sdk/System/Library/Frameworks/Kernel.framework/Headers" || { echo "Missing kernel headers in $sdk" >&2; exit 1; }
mkdir -p build
out=$(mktemp -d build/compile.XXXXXXXX)
trap 'rm -rf "$out"' EXIT
if [[ $# -gt 1 || ( $# -eq 1 && $1 != --bundle ) ]]; then
    echo 'Usage: tools/build.sh [--bundle]' >&2
    exit 2
fi
python3 -B tools/prepare.py "$out"
flags=(-arch x86_64 -mmacosx-version-min=26.5 -isysroot "$sdk")
cc=("${flags[@]}" -I"$sdk/System/Library/Frameworks/Kernel.framework/Headers"
    -mkernel -DKERNEL -DKERNEL_PRIVATE -DDRIVER_PRIVATE -DAPPLE -DNeXT
    -fno-builtin -fno-common -fno-stack-protector -Wall -Wextra -Werror
    -Wno-deprecated-declarations -Wno-inconsistent-missing-override -O2)
cxx=("${cc[@]}" -std=gnu++17 -fno-exceptions -fno-rtti -fapple-kext)
clang++ "${cxx[@]}" -DASM_POLL047 -Xclang -fdump-vtable-layouts -fstack-usage -c "$out/src/PollHAL039.cpp" -o "$out/poll.o" >"$out/dump"
clang "${cc[@]}" -std=gnu11 -c "$out/src/info.c" -o "$out/info.o"
clang++ "${flags[@]}" -Xlinker -kext -nostdlib -lkmodc++ -lkmod "$out/poll.o" "$out/info.o" -o "$out/ASM4242CM"
dwarfdump --uuid "$out/ASM4242CM" | tee "$out/uuid"
nm -u "$out/ASM4242CM" |sort > "$out/imports"
plutil -lint "$out/src/Info.plist"
diff -u profiles/imports-25G241.txt "$out/imports"
plutil -lint profiles/USBMap-UXHC.kext/Contents/Info.plist
shasum -a 256 "$out/ASM4242CM" "$out/src/Info.plist"
if [[ $# == 0 ]]; then
    echo 'Driver compiled. No installable bundle retained.'
else
    dest=$(mktemp -d build/bundle.XXXXXXXX)
    bundle="$dest/ASM4242CM.kext/Contents"
    mkdir -p "$bundle/MacOS"
    cp "$out/src/Info.plist" "$bundle/"
    cp "$out/ASM4242CM" "$bundle/MacOS/"
    echo "Unsigned research bundle in $dest"
fi
