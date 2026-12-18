#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
test -z "$(git status --porcelain)" || { echo 'Commit or set aside outstanding changes first.' >&2; exit 1; }
revision=$(git rev-parse HEAD)
name=asm4242-macos-driver-kit-$(cat VERSION)-${revision:0:12}
mkdir -p dist
work=$(mktemp -d dist/check.XXXXXXXX)
trap 'rm -rf "$work"' EXIT
git archive --format=tar --prefix="$name/" "$revision" | gzip -n > "$work/$name.tar.gz"
tar -xzf "$work/$name.tar.gz" -C "$work"
make -C "$work/$name" check
mv "$work/$name.tar.gz" dist/
cd dist
shasum -a 256 "$name.tar.gz" | tee "$name.tar.gz.sha256"
echo "$revision" > "$name.commit"
