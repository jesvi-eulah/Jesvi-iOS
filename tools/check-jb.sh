#!/bin/bash
# Static preflight for the staged rootless Procursus/Sileo tree. This proves the package
# contents and startup wiring are present; opening Sileo and installing a package still
# requires a booted phone and a working Wi-Fi connection.
set -euo pipefail

prefix=jb/root/var/jb
app="$prefix/Applications/Sileo.app"
status="$prefix/Library/dpkg/status"
sources="$prefix/etc/apt/sources.list.d/procursus.sources"
check_unix_modes=1
case "$(uname -s)" in
	MINGW*|MSYS*|CYGWIN*) check_unix_modes=0 ;;
esac

need() {
	if [ ! -e "$1" ] && [ ! -L "$1" ]; then
		echo "check-jb.sh: missing $1" >&2
		exit 1
	fi
}

need "$app/Info.plist"
need "$app/giveMeRoot"
if [ "$check_unix_modes" = 1 ] &&
	{ [ ! -x "$app/giveMeRoot" ] || [ ! -u "$app/giveMeRoot" ]; }; then
	echo "check-jb.sh: Sileo's giveMeRoot must be executable and set-user-ID" >&2
	exit 1
fi

for tool in apt-get dpkg dpkg-query uiopen uicache; do
	need "$prefix/usr/bin/$tool"
	if [ "$check_unix_modes" = 1 ] && [ ! -x "$prefix/usr/bin/$tool" ]; then
		echo "check-jb.sh: $tool is not executable" >&2
		exit 1
	fi
done
need "$prefix/bin/sh"
need "$prefix/usr/libexec/firmware"
need "$prefix/usr/lib/TweakLoader.dylib"
need "$prefix/usr/lib/TweakInject/PreferenceLoader.dylib"
need "$prefix/usr/lib/TweakInject/PreferenceLoader.plist"
need "$prefix/usr/lib/libprefs.dylib"
# PreferenceLoader links through both of these rootless paths. Its Settings
# entries and preference bundles must also have their own writable locations.
need "$prefix/usr/lib/libellekit.dylib"
need "$prefix/Library/Frameworks/CydiaSubstrate.framework/CydiaSubstrate"
need "$prefix/Library/PreferenceBundles"
need "$prefix/Library/PreferenceLoader/Preferences"
python3 - "$prefix/usr/lib/TweakInject/PreferenceLoader.plist" <<'EOF'
import plistlib
import sys

with open(sys.argv[1], "rb") as stream:
    config = plistlib.load(stream)
if config.get("Filter") != {"Bundles": ["com.apple.Preferences"]}:
    sys.exit("check-jb.sh: unexpected PreferenceLoader Settings filter")
EOF
need "$prefix/etc/ssl/certs/cacert.pem"
need "$prefix/prep.sh"
grep -Fq '/var/jb/bin/sh /var/jb/prep.sh' userland/rc.jobs.jb-boot || {
	echo "check-jb.sh: daily JB boot job does not run Sileo preparation" >&2
	exit 1
}
if [ "$check_unix_modes" = 1 ] && [ ! -x "$prefix/prep.sh" ]; then
	echo "check-jb.sh: per-boot Sileo preparation script is not executable" >&2
	exit 1
fi
need "$sources"
need "$status"

grep -Fq 'URIs: https://apt.procurs.us' "$sources" || {
	echo "check-jb.sh: Procursus apt source is missing" >&2
	exit 1
}
grep -Fxq 'Suites: iphoneos-arm64-rootless/1800' "$sources" || {
	echo "check-jb.sh: unexpected Procursus bootstrap suite" >&2
	exit 1
}
awk -v RS='' 'index($0, "Package: org.coolstar.sileo") && index($0, "Status: install ok installed") { found=1 }
	END { exit !found }' "$status" || {
	echo "check-jb.sh: Sileo is absent or not marked installed in dpkg status" >&2
	exit 1
}
awk -v RS='' 'index($0, "Package: preferenceloader") &&
	index($0, "Version: 2.2.8") && index($0, "Architecture: iphoneos-arm64") &&
	index($0, "Status: install ok installed") { found=1 }
	END { exit !found }' "$status" || {
	echo "check-jb.sh: rootless PreferenceLoader 2.2.8 is absent from dpkg status" >&2
	exit 1
}
grep -Fq '/redwood/lib/libredwood-tweaks.dylib Preferences' userland/build.sh || {
	echo "check-jb.sh: the tweak loader is not injected into Preferences" >&2
	exit 1
}
grep -Fq 'Acquire::https::CaInfo "/var/jb/etc/ssl/certs/cacert.pem";' \
	"$prefix/etc/apt/apt.conf.d/10redwood.conf" || {
	echo "check-jb.sh: apt certificate configuration is missing" >&2
	exit 1
}

if [ "$check_unix_modes" = 0 ]; then
	echo "check-jb.sh: Windows filesystem does not preserve Unix executable/set-user-ID bits; the macOS build runner will check them"
fi
echo "check-jb.sh: Sileo, apt, root helper, ElleKit, PreferenceLoader 2.2.8 and per-boot setup are staged"
