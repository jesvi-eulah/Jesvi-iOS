/* MIT. Idle and active polling intervals for the S20 modem worker. */
#ifndef REDWOOD_MODEM_POLL_H
#define REDWOOD_MODEM_POLL_H

#define CELLULAR_POLL_ACTIVE_US 1000u
#define CELLULAR_POLL_IDLE_US   10000u
#define CELLULAR_WATCHDOG_COOLDOWN_S 900u

/*
 * Stay mode carries SMS, IMS voice and packet data. Poll at 1 ms when work was
 * observed, and back off to 10 ms only while online and idle. A new event can
 * wait up to one idle interval; activity returns the worker to 1 ms polling.
 * Boot handshakes and diagnostic runs retain their 1 ms cadence.
 */
static inline unsigned
cellular_poll_delay_us(int stay_mode, int online, int activity)
{
    return stay_mode && online && !activity
        ? CELLULAR_POLL_IDLE_US
        : CELLULAR_POLL_ACTIVE_US;
}

/* Require a durable cooldown marker before an automatic modem reset. */
static inline int
cellular_watchdog_marker_ready(int opened, int written, int synced, int closed)
{
    return opened && written && synced && closed;
}

/* A missing or recent marker suppresses automatic modem-reset churn. */
static inline int
cellular_watchdog_restart_allowed(int has_last_restart, long now, long last_restart)
{
    return !has_last_restart ||
        (now >= last_restart && (unsigned long)(now - last_restart) >= CELLULAR_WATCHDOG_COOLDOWN_S);
}

#endif
