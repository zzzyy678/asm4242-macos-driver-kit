#!/bin/bash
# Export only the current source tree. Never copy old refs, remotes or tags.
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
test -z "$(git status --porcelain)" || { echo 'Commit changes before exporting.' >&2; exit 1; }
make verify
revision=$(git rev-parse HEAD)
tree=$(git rev-parse "$revision^{tree}")
mkdir -p dist
work=$(mktemp -d dist/export.XXXXXXXX)
trap 'rm -rf "$work"' EXIT
name="asm4242-$(cat VERSION)-source"
git archive --format=tar --prefix="$name/" "$revision" | tar -xf - -C "$work"
(
    cd "$work/$name"
    git -c init.defaultBranch=main init --quiet --template=
    git add --all
    test "$(git write-tree)" = "$tree"
    export GIT_AUTHOR_NAME='ASM4242CM' GIT_AUTHOR_EMAIL='zzzyy678@users.noreply.github.com'
    export GIT_COMMITTER_NAME="$GIT_AUTHOR_NAME" GIT_COMMITTER_EMAIL="$GIT_AUTHOR_EMAIL"
    git -c commit.gpgSign=false commit --quiet -m "ASM4242CM $(cat VERSION) research preview"
    test "$(git rev-list --count --all)" = 1
    test -z "$(git remote)"
    test "$(git rev-parse 'HEAD^{tree}')" = "$tree"
    make check
    test -z "$(git status --porcelain)"
    rmdir build
)
dest=$(mktemp -d "dist/$name.XXXXXXXX")
mv "$work/$name" "$dest/asm4242-macos-driver-kit"
echo "Verified single-commit snapshot: $dest/asm4242-macos-driver-kit"
