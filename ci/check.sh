#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
python3 tools/release/manage.py validate
python3 -m unittest discover -s tools/release/tests -v
python3 tools/passcode/test_build_integration.py
if [ "$(uname -s)" = Darwin ]; then
    python3 tools/passcode/test_restore_files.py
    python3 tools/passcode/test_native_adapter.py
else
    echo 'Apple framework tests run in the required macOS kernel job.'
fi
test_dir=$(mktemp -d)
trap 'rm -rf "$test_dir"' EXIT
cc -std=c99 -Wall -Wextra -Werror tools/release/tests/data_volume_test.c -o "$test_dir/data-volume"
"$test_dir/data-volume"
cc -std=c99 -Wall -Wextra -Werror tools/release/tests/clock_test.c -o "$test_dir/clock"
"$test_dir/clock"
cc -std=c11 -Wall -Wextra -Werror -iquote xnu/files/bsd/sys tools/tests/gpu_policy.c -o "$test_dir/gpu-policy"
"$test_dir/gpu-policy"
cc -std=c11 -Wall -Wextra -Werror -iquote xnu/files/bsd/sys tools/tests/interactive.c -o "$test_dir/interactive"
"$test_dir/interactive"
python3 tools/power/test_efficiency.py
python3 tools/tests/test_z3s_standby.py
python3 tools/tests/test_wifi_wake.py
cc -std=c11 -Wall -Wextra -Werror -iquote xnu/files/bsd/sys tools/tests/passive_scan.c -o "$test_dir/passive-scan"
"$test_dir/passive-scan"
cc -std=c11 -Wall -Wextra -Werror tools/tests/tweak_filter.c -o "$test_dir/tweak-filter"
"$test_dir/tweak-filter"
cc -std=c11 -Wall -Wextra -Werror tools/cellular/tests/modem_poll_test.c -o "$test_dir/modem-poll"
"$test_dir/modem-poll"
cc -std=c11 -Wall -Wextra -Werror tools/cellular/tests/carrier_sms_test.c -o "$test_dir/carrier-sms"
"$test_dir/carrier-sms"
for file in build.sh tools/cellular/build-z3s.sh ci/*.sh x1slte.sh y2s.sh sysimage/fetch.sh tools/y2s/*.sh userland/build.sh userland/build-gpu-y2s.sh xnu-deps/setup.sh; do
    bash -n "$file"
done
python3 -m py_compile sysimage/*.py tools/y2s/*.py
git diff --check
