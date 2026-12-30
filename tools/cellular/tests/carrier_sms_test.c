/* MIT. Offline checks for carrier selection and SMS-DELIVER decoding. */
#include <assert.h>
#include "../carrier.h"
#include "../sms-pdu.h"

int main(void)
{
    assert(digi_ro_sim("226050000000000"));
    assert(!digi_ro_sim("22605") && !digi_ro_sim("22605x"));
    assert(!digi_ro_sim("226010000000000") && !digi_ro_sim("405800000000000"));
    assert(ro_national_number("0700000000"));
    assert(!ro_national_number("0040000000") && !ro_national_number("123"));
    assert(!ro_national_number("070000000x") && !ro_national_number("+40700000000"));

    char from[64], text[64], date[32];
    /* Empty SMSC, numeric sender +1234, one GSM septet. */
    uint8_t pdu[]={0,0,4,0x91,0x21,0x43,0,0,0x62,0x21,0x12,0,0,0,0,1,0x41,0};
#define DECODE(n) sms_decode(pdu,(n),from,sizeof(from),text,sizeof(text),date,sizeof(date))
    assert(DECODE(17)==0 && !strcmp(from,"+1234") && !strcmp(text,"A"));
    for (unsigned n=0;n<17;n++) assert(DECODE(n)<0);
    pdu[7]=8; pdu[15]=2; pdu[16]=0x02; pdu[17]=0x19; /* Romanian small s with comma */
    assert(DECODE(18)==0 && !strcmp(text,"ș"));
    assert(DECODE(17)<0);
    pdu[1]=0x40; pdu[16]=32; /* header would extend beyond the data */
    assert(DECODE(18)<0);
    pdu[0]=255;
    assert(DECODE(18)<0);
    puts("Carrier selection and SMS decoding passed");
    return 0;
}
