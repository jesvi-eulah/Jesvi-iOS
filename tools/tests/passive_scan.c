#include <assert.h>
#include "redwood_sta.h"

int main(void)
{
    struct redwood_sta_scan a = {.passive = true, .frequency_count = 2,
        .frequencies = {2412, 2437}, .dwell_ms = 80};
    struct redwood_sta_scan b = a;
    assert(rw_same_passive_scan(&a, &b));
    b.frequencies[2] = 5180;
    assert(rw_same_passive_scan(&a, &b));
    b.frequency_count = 3;
    assert(!rw_same_passive_scan(&a, &b));
    b = a;
    b.frequencies[1] = 2462;
    assert(!rw_same_passive_scan(&a, &b));
    b = a;
    b.passive = false;
    assert(!rw_same_passive_scan(&a, &b));
    b = a;
    b.dwell_ms++;
    assert(!rw_same_passive_scan(&a, &b));
    b = a;
    b.ssid_length = 1;
    assert(!rw_same_passive_scan(&a, &b));
    b = a;
    a.frequency_count = b.frequency_count = 65;
    assert(!rw_same_passive_scan(&a, &b));
    a.frequency_count = b.frequency_count = 0;
    assert(!rw_same_passive_scan(&a, &b));
    return 0;
}
