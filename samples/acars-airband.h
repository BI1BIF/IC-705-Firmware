#ifndef IC705_ACARS_AIRBAND_H
#define IC705_ACARS_AIRBAND_H

static inline unsigned acars_airband_am(void)
{
    unsigned hz=*(volatile unsigned *)0x20380714;
    return (*(volatile unsigned char *)0x203e2128>>4)==6 &&
           hz>=118000000 && hz<137000000;
}

#endif
