# Galaxy S20 Ultra (SM-G988B, z3s)

**Development build. Hardware qualification is pending.**

## What the build is

The S20 Ultra is built on the S20+ (y2s) image path. It boots the same Exynos 990 kernel, the
Mu-y2s UEFI loader and the shared stock boot device tree, with its own board config
(`common/devices/z3s.conf`), boot line (`devices/exynos990/z3s/z3s.cmdline`) and TWRP ZIP
(`Jesvi-iOS_<version>_<date>_fresh_z3s.zip`).

Why this is expected to boot:

| | S20 Ultra | Source |
|---|---|---|
| Boot DTB | byte-identical to S20/S20+ (`ffcad4d6…`) | N1709/z3sios, our backups |
| super / boot / recovery | 9437184000 / 61865984 / 69009408, same as S20+ | ExtremeROM `target/z3s`, installer checks on the phone |
| RAM / memory map | 12 GB, same as S20+ | Samsung specs |
| Panel | s6e3hab family, 1440x3200, like the S20+ | ExtremeROM, z3sios |
| Touch, Wi-Fi, gauge | sec_ts, BCM4375, MAX77705 | z3sios (display, touch, Wi-Fi, GPU worked there) |

## First-boot profile

On: display, touch, GPU/Metal, storage, battery/charging, USB, Wi-Fi, Bluetooth, audio path, CPU/thermal.
Off until confirmed on a z3s: **camera** (108 MP HM1 + periscope need their own profile), **flash**,
**sensor hub** (auto-brightness, rotation), **haptics**.

16 GB RAM models (512 GB storage) use a different memory map and are not covered yet.

## Graphics profile

- `fb_mode=2` uses 1080x2400 at the panel's fixed 60 Hz mode. FHD renders about 44% fewer
  pixels than 1440x3200, and 60 Hz halves the panel scan rate compared with the 120 Hz mode.
  This is the z3s default while its reported heat and battery drain are investigated; the driver
  still supports 120 Hz with `fb_mode=1`.
- Dynamic DVFS (`dvfs=2`) and the kernel's **balanced** performance profile (`perf_profile=1`, its
  default) are enabled. That profile keeps the 96 C big-core cutoff, caps the M5 cores at 1586 MHz
  and the GPU at 572 MHz, and leaves the existing thermal limits active. These settings were
  selected on the S20; z3s temperature, battery and frame pacing still need their own measurements.
- `metal=1 camtl=1` keeps CoreAnimation on the Mali-backed Metal path used by the shared
  graphics setup. `mediamtl=0` keeps the unqualified media capture path from receiving the
  Metal device; z3s camera support remains off until its profile is confirmed.
- When GPU interrupts are available, the Mali queue can sleep immediately during thermal
  throttling, Low Power Mode or screen-off operation. Active rendering retains the normal
  2 ms spin budget.

The z3s build omits the Metal driver's recurring performance reports and the associated
locks for each draw, allocation and command submission. GPU completion handlers and error
handling remain enabled. UIKit compatibility checks now run six times during startup,
with additional checks when windows appear or an app becomes active.

## Heat and battery

In v1.0.1 the battery thermistor also informs the clock governor. At 40°C the
CPU boost limits tighten and the GPU worker uses interrupts. At 42°C the GPU
and memory ceilings drop to 455 and 1352 MHz. The second stage clears at 40°C,
the first at 38°C. Existing lower ceilings take priority. Charging is unchanged.

The Wi-Fi scan worker sleeps between checks. With the display off and Wi-Fi
disconnected, successful passive scans of the same channels and dwell time can
reuse a nonempty result for up to 30 seconds. Setting the existing
`kern.redwood.wifi_scan_gap` to zero disables reuse. Named and active channel
scans still use the radio. This does not enable full system suspend.

The stock gallery helper repeatedly crashed on this model. Its launch entry is
omitted. Use Settings → Tweaks for still images. Reopen the page for fresh
device readings. Cask3 animations are skipped in Settings only.

The z3s profile enables `dvfs_quiet=1`. The balanced limits now apply to sliding boost
ceilings too. With no active boost the
governor can step down after three quiet samples. `net_quiet=1` shortens the time Wi-Fi
continues polling rapidly after a burst. The display stays at 60 Hz. These are changes to
power management. On v0.8 the user reported continued overheating and poor battery life.

In v0.9 the governor distinguishes isolated redraws from animation by checking for a pair of
swaps within 55 ms. Touch and display wake can still boost the first frame. The touch tail
lasts 250 ms. After 20 light 50 ms samples, memory can drop from 2028 MHz to the existing
1352 MHz level. Input, animation and sustained work restore bandwidth within the active
profile's limits. Screen-off and thermal limits keep priority. Measure these changes on z3s.

In v0.10.0, quiet mode skips the immediate clock wakeup for an isolated redraw. A
second frame within 55 ms still wakes the governor. After the last such pair, the
frame floor expires after 75 ms without touch, or 120 ms during touch. The governor
reports wakeups separately from the touchscreen's physical press count. Compare
the frame floor with `sec_ts` and `fb:` samples over the same time interval.

The board profile reports a rated design capacity of 4855 mAh. The MAX77705
registers use a separate conversion. The raw gauge estimate and the placeholder
cycle count cannot establish battery health. Charging and thermal protections remain enabled.

## Storage

On native UFS boots the disk0 capacity calculation includes only whole units whose
GPT was matched on the controller. An extra block device enumerated by UEFI can
otherwise inflate this number. This affects reporting only. Settings → Tweaks →
Data volume reads the mounted /private/var filesystem directly. Its usable size
excludes system partitions and differs from the nominal 128 GB capacity.

## Release

Run **Release Jesvi iOS for S20 Ultra** from the default branch with a new numeric
version such as `0.10.0`. It publishes a regular release after verifying the fresh
installer and Restore ZIP against the build commit and checksums. Extract the
outer download once. Both flashable ZIPs erase user data.
The daily image skips the boot stress test and leaves package index refresh to Sileo.
A source review found no evidence of a continuously running crypto miner. Establishing
the cause of the reported heat requires readings from the running phone.

## Cellular and Messages

**Known issue on DIGI Romania.** The v0.8 device detected the SIM but had no signal.
Calls and SMS failed. v0.9 leaves the radio implementation unchanged.

Fresh z3s images compile the modem service, IMS client, Messages bridge and Cellular
settings from source. The SIM's home network selects the profile. For DIGI Romania
(226-05), the image uses the [monthly plan APN](https://www.digi.ro/servicii/telefonie-mobila/optim/digi-mobil-optim-2)
`internet` unless overridden. The IMS realm uses `mnc005`. Local ten-digit Romanian numbers
use +40 and short numbers retain their original digits. The status bar drops stale modem
readings. A network code by itself does not establish that calls work.

The separate IMS connection can start without an IPv6 internet connection. IMS still
requires its own IPv6 connection and carrier registration. IPv4-only data and PAP support
remain unverified. The code supports incoming messages from the modem and IMS. Outgoing DIGI
texts require a network service centre learned from an incoming IMS text. Keep a working
phone available for calls, including emergencies.

## Settings and wallpapers

The rootless prefix stages PreferenceLoader 2.2.8 with a Settings-specific filter.
The loader waits for the Settings controller to load before scanning tweaks. Each tweak
still needs a compatible preference bundle. After installing one, follow Sileo's respring
prompt and fully close and reopen Settings.

Open **Settings → Tweaks**. The page reads installed PreferenceLoader entries, applies
their compatibility filters and uses libprefs to open them. It also shows battery
temperature and thermal pressure when the page loads. Reopen it to refresh the readings.

The v0.8 native Lock Screen switcher flickered and left a black screen on z3s. The
new build blocks that scene. In **Settings → Tweaks → Wallpaper**, select **Choose Image
from Files** to apply a still image to both screens. **Use System Wallpaper** removes the
custom image. The original file stays in Files. This alternative has no live wallpaper
editor. A fresh install keeps the existing system artwork.

## App Store

On the base S20, sign-in and browsing were demonstrated with an Apple-account relay that runs on a
separate Mac and is not part of this fresh z3s image. App installation and the account/profile tab
still need device authorization and FairPlay provisioning. This z3s build has not been tested with
App Store sign-in. The newer official HackiOS store work is documented for its Darwin 27/iOS 27
tree; it is not a compatible drop-in update for this iOS 16.5 build. See the [Darwin 16.5 status](https://github.com/oosexgang/hakios-xnu-kernel/blob/af2c28996adea7dabcc63fe323a8170e1e8b9dd3/userland/README.md)
and the [newer sapd/store integration notes](https://github.com/oosexgang/hakios-xnu-kernel/blob/af2c28996adea7dabcc63fe323a8170e1e8b9dd3/tools/sapd/README.md).

## Testing

1. TWRP, unlocked bootloader, Android backed up (fresh install erases userdata).
2. Flash the `z3s` ZIP. It refuses any phone that is not an SM-G988B, or whose boot, recovery or
   super partition differs.
3. In Settings → Tweaks, open an installed preference pane and check that its values persist.
4. Try a still image and reset it. Confirm the Lock Screen no longer turns black on a
   long press and that normal locking and unlocking work repeatedly.
5. For a battery comparison, use the same brightness, network and apps with the charger
   disconnected. Record the charge level at the start and end of an equal period on the
   Home Screen. Stop if the phone becomes hot.
6. To return to Android, use the z3s Restore ZIP, then Format Data and install an Android
   ROM. The Restore ZIP does not recover personal files.

To turn a feature on, add its boot argument to `devices/exynos990/z3s/z3s.cmdline` and
`TARGET_BOOTARGS` in `target.conf` (they must match; `ci/check.sh` tests that), then open a PR.
