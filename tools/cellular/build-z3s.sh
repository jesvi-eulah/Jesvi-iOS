#!/bin/bash
# z3s uses the current IMS engine and SMS/Settings bridges on every fresh install.
# The shared userland build runs on a Mac with the pinned iOS SDK from xnu-deps.
set -euo pipefail
cd "$(dirname "$0")/../.."
export PATH="/usr/bin:/bin:$PATH"  # real xcrun, clang, codesign (not kernel build wrappers)
export SDK="${THEOS:?missing THEOS}/sdks/iPhoneOS16.5.sdk"
out="$PWD/userland/obj/z3s-cellular"
mkdir -p "$out"

# Build only opencore-amr 0.1.6's narrowband codec. The Debian orig tarball
# is the upstream archive. Never use a host library or an unverified download.
src=$(mktemp -d "$out/opencore.XXXXXX")
trap 'rm -rf "$src"' EXIT
sha=483eb4061088e2b34b358e47540b5d495a96cd468e361050fae615b1809dc4a1
curl --fail --location --retry 3 --proto '=https' --max-time 120 \
    https://deb.debian.org/debian/pool/main/o/opencore-amr/opencore-amr_0.1.6.orig.tar.gz \
    -o "$src/amr.tar.gz"
(
    cd "$src"
    printf '%s  amr.tar.gz\n' "$sha" | shasum -a 256 -c -
    tar xzf amr.tar.gz
    cd opencore-amr-0.1.6
    flags="-target arm64-apple-ios16.0 -isysroot $SDK -O2"
    # The amrnb makefile compiles its .cpp units in C mode (-x c).
    # Pass target and optimization flags only, without forcing a C++ dialect.
    CC="$(xcrun -f clang)" CXX="$(xcrun -f clang++)" AR="$(xcrun -f ar)" RANLIB="$(xcrun -f ranlib)" \
        CFLAGS="$flags" CXXFLAGS="$flags" \
        ./configure --build="$(uname -m)-apple-darwin$(uname -r)" --host=aarch64-apple-darwin \
        --prefix="$src/codec" --disable-shared --enable-static
    make -C amrnb -j4
    make -C amrnb install
)
AMR="$src/codec" bash tools/cellular/build-ims.sh "$out/redwood-ims"

xcrun clang -target arm64-apple-ios16.0 -isysroot "$SDK" -O2 -fobjc-arc -fblocks \
    -dynamiclib -framework Foundation -install_name /var/jb/usr/lib/TweakInject/RedwoodSMS.dylib \
    userland/src/sms_bridge.m -o "$out/RedwoodSMS.dylib"
codesign --force --sign - --timestamp=none "$out/RedwoodSMS.dylib"
xcrun clang -target arm64-apple-ios16.5 -isysroot "$SDK" -O2 -Wall -Wextra -Werror -fobjc-arc -fblocks \
    -dynamiclib -framework Foundation -framework UIKit -framework CoreGraphics -framework ImageIO \
    -install_name /redwood/lib/libredwood-still.dylib userland/src/still_wallpaper.m -o "$out/libredwood-still.dylib"
codesign --force --sign - --timestamp=none "$out/libredwood-still.dylib"
CC="$(xcrun -f clang)" CELLULAR_SDK="$SDK" CELLULAR_OUT="$out" bash tools/cellular/build-ui.sh
