"""Exercise the actual driver routines with scripted firmware and wait events."""
import os
from pathlib import Path
import subprocess
import tempfile

dev = Path(__file__).resolve().parents[2] / "xnu/files/bsd/dev"
radio = (dev / "redwood_bcm4375.c").read_text(encoding="utf-8")
net = (dev / "redwood_net.c").read_text(encoding="utf-8")
power = radio[radio.index("static void\npower_save_follow"):radio.index("static void\nsignal_thread")]
poll = net[net.index("enum { NET_POLL_ACTIVE"):net.index("/* What has gone through")]

program = r'''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
static int external, pm_fixed = -1, wifi_scroff = 1, set_calls, get_calls, writes;
static int last_dtim, dtim_error, pm_error, get_error, actual, requested;
static int redwood_battery_external(void) { return external; }
#define blog(...) ((void)0)
#define WLC_SET_PM 1
#define WLC_GET_PM 2
static int iovar_int(const char *name, int v) {
    if (!strcmp(name, "pm2_sleep_ret")) { assert(v == 200); return 0; }
    assert(!strcmp(name, "bcn_li_dtim"));
    last_dtim = v; writes++; return dtim_error;
}
static int ioctl(int cmd, int32_t *p, unsigned a, unsigned b) {
    assert(a == 4 && b == 4);
    if (cmd == WLC_SET_PM) { set_calls++; requested = *p; *p = 99; return pm_error; }
    assert(cmd == WLC_GET_PM); get_calls++; *p = actual; return get_error;
}
volatile int redwood_display_is_on = 1;
static struct link_stub { int wireless; } wifi = {1}, *net_link = &wifi;
static unsigned armed, woke, blocked, cancelled, delayed;
static unsigned swap(unsigned *p, unsigned v) { unsigned old = *p; *p = v; return old; }
#define os_atomic_xchg(p, v, order) swap(p,v)
#define os_atomic_cmpxchg(p, a, b, order) (*(p) == (a) && ((*(p) = (b)) == (b)))
#define thread_wakeup(e) do { assert(armed); woke++; } while(0)
#define assert_wait_timeout(e, kind, ms, unit) (armed = (ms))
#define clear_wait(t, status) (cancelled++)
#define thread_block(cont) (blocked++)
#define delay_for_interval(ms, unit) (delayed = (ms))
''' + power + poll + r'''
int main(void) {
    actual = 1;
    power_save_follow(1, 0);
    assert(requested == 1 && last_dtim == 3);
    dtim_error = 1;
    power_save_follow(1, 1);
    assert(last_dtim == 0 && requested == 2 && set_calls == 2);
    dtim_error = 0; actual = 2;
    power_save_follow(1, 1);
    power_save_follow(1, 1);
    assert(writes == 3 && set_calls == 3 && get_calls == 3);
    get_error = 1; dtim_error = 1;
    for (int i = 0; i < 10; i++) power_save_follow(2, 1);
    assert(writes == 6 && set_calls == 6 && get_calls == 6);
    get_error = dtim_error = 0; external = pm_error = 1;
    power_save_follow(2, 1);
    assert(requested == 0 && get_calls == 6 && writes == 7);
    pm_error = actual = 0;
    power_save_follow(2, 1);
    assert(set_calls == 8 && get_calls == 7 && writes == 7);
    external = 0; pm_fixed = actual = 2;
    power_save_follow(3, 0);
    assert(requested == 2 && last_dtim == 0 && writes == 8);

    net_quiet = 1;
    net_poll_kick(false);
    net_poll_wait(25);
    assert(cancelled == 1 && blocked == 0 && !woke);
    assert(swap(&net_poll_state, NET_POLL_ACTIVE) == NET_POLL_SENT);
    net_poll_wait(10);
    assert(armed == 10 && blocked == 1);
    net_poll_kick(false); net_poll_kick(false);
    assert(woke == 1 && swap(&net_poll_state, NET_POLL_ACTIVE) == NET_POLL_SENT);
    redwood_display_is_on = 0;
    net_poll_wait(100); net_poll_kick(false);
    assert(armed == 100 && woke == 1 && net_poll_state == NET_POLL_WAITING);
    net_poll_kick(true);
    assert(woke == 2 && net_poll_state == NET_POLL_SENT);
    net_poll_state = NET_POLL_ACTIVE;
    redwood_display_is_on = 1;
    net_poll_wait(2);
    assert(delayed == 2);
    wifi.wireless = 0; net_poll_kick(false); net_poll_wait(25);
    assert(delayed == 25 && net_poll_state == NET_POLL_ACTIVE);
    wifi.wireless = 1; net_quiet = 0; net_poll_kick(false); net_poll_wait(10);
    assert(delayed == 10 && net_poll_state == NET_POLL_ACTIVE);
    return 0;
}
'''
with tempfile.TemporaryDirectory() as work:
    src = Path(work) / "wifi.c"
    exe = Path(work) / ("wifi.exe" if os.name == "nt" else "wifi")
    src.write_text(program, encoding="utf-8")
    cc = [os.environ.get("CC", "cc")]
    if Path(cc[0]).stem == "zig":
        cc.append("cc")
    subprocess.run([*cc, "-std=c11", "-Wall", "-Wextra", "-Werror", str(src), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print("Wi-Fi wake and power transitions passed")
