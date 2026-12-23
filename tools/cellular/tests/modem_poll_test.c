#include <assert.h>
#include "../modem_poll.h"

int
main(void)
{
    assert(CELLULAR_POLL_IDLE_US == 10000u);
    assert(CELLULAR_POLL_ACTIVE_US == 1000u);
    assert(cellular_poll_delay_us(1, 1, 0) == CELLULAR_POLL_IDLE_US);
    assert(cellular_poll_delay_us(1, 1, 1) == CELLULAR_POLL_ACTIVE_US);
    assert(cellular_poll_delay_us(1, 0, 0) == CELLULAR_POLL_ACTIVE_US);
    assert(cellular_poll_delay_us(0, 1, 0) == CELLULAR_POLL_ACTIVE_US);
    assert(cellular_watchdog_restart_allowed(0, 0, 0));
    assert(!cellular_watchdog_restart_allowed(1, 0, 0));
    assert(!cellular_watchdog_restart_allowed(1, 899, 0));
    assert(cellular_watchdog_restart_allowed(1, 900, 0));
    assert(cellular_watchdog_restart_allowed(1, 10000, 0));
    assert(!cellular_watchdog_restart_allowed(1, 9999, 10000));
    assert(cellular_watchdog_marker_ready(1, 1, 1, 1));
    assert(!cellular_watchdog_marker_ready(0, 1, 1, 1));
    assert(!cellular_watchdog_marker_ready(1, 0, 1, 1));
    assert(!cellular_watchdog_marker_ready(1, 1, 0, 1));
    assert(!cellular_watchdog_marker_ready(1, 1, 1, 0));
    return 0;
}
