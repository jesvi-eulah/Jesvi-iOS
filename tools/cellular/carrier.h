/* MIT. Home-network selection must never use the visited network while roaming. */
#ifndef REDWOOD_CARRIER_H
#define REDWOOD_CARRIER_H
#include <string.h>

/* DIGI Romania postpaid: https://www.digi.ro/servicii/telefonie-mobila/optim/digi-mobil-optim-2
 * MCC 226 and two-digit MNC 05. Only the carrier prefix is used in this profile. */
static inline int digi_ro_sim(const char *imsi)
{
    size_t n = strlen(imsi);
    return n >= 6 && n <= 15 && !strncmp(imsi, "22605", 5) && strspn(imsi, "0123456789") == n;
}

/* Romanian national numbers are ten digits including trunk prefix 0.
 * Keep short codes, services and international dialling separate. */
static inline int ro_national_number(const char *number)
{
    return number[0] == '0' && number[1] != '0' &&
        strlen(number) == 10 && strspn(number, "0123456789") == 10;
}
#endif
