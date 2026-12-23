#!/bin/bash
# Compile the same z3s telephony components as the image job, without device
# inputs, signing identities or an Apple filesystem extraction.
set -euo pipefail
cd "$(dirname "$0")/.."
rev=$(python3 -c 'import json; print(json.load(open("ci/sources.lock.json"))["sources"]["ios-sdk"]["commit"])')
export THEOS="$PWD/xnu-deps/theos-mac"
if [[ ! -d "$THEOS/sdks/iPhoneOS16.5.sdk/usr/include" ]]; then
    # The kernel job may have restored a cached kernel without setting up the SDK.
    THEOS=$(mktemp -d "${TMPDIR:-/tmp}/z3s-check.XXXXXX")
    trap 'rm -rf "$THEOS"' EXIT
    git init -q "$THEOS/sdks-git"
    git -C "$THEOS/sdks-git" remote add origin https://github.com/theos/sdks.git
    git -C "$THEOS/sdks-git" sparse-checkout init --cone
    git -C "$THEOS/sdks-git" sparse-checkout set iPhoneOS16.5.sdk
    git -C "$THEOS/sdks-git" fetch -q --depth 1 --filter=blob:none origin "$rev"
    git -C "$THEOS/sdks-git" checkout -q --detach "$rev"
    ln -s sdks-git "$THEOS/sdks"
fi
[[ "$(git -C "$THEOS/sdks-git" rev-parse HEAD)" == "$rev" ]]
# Exercise the parser on Foundation, separately from the arm64-only UI build.
parser=$(mktemp "${TMPDIR:-/tmp}/z3s-parser.XXXXXX")
xcrun --sdk macosx clang -fobjc-arc -Wall -Wextra -Werror -framework Foundation \
    tools/tests/tweak_entry.m -o "$parser"
chmod u+x "$parser"
"$parser"
rm -f "$parser"
bash tools/cellular/build-z3s.sh
for bin in redwood-ims RedwoodSMS.dylib RedwoodCellular.dylib libredwood-still.dylib; do
    xcrun lipo "userland/obj/z3s-cellular/$bin" -verify_arch arm64
    codesign --verify "userland/obj/z3s-cellular/$bin"
done
