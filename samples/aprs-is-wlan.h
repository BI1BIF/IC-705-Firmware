#ifndef IC705_APRS_IS_WLAN_H
#define IC705_APRS_IS_WLAN_H
#include <stdint.h>
/* J140/E140 share these RAM caches. Validate against both native WLAN and
   NetApp event handlers before using this binding with another factory base. */
static inline unsigned aprsis_wlan_driver_ready(void)
{
    uint16_t driver=*(volatile const uint16_t *)0x20381ddc;
    /* The stock command gate allows activity bits 3/4 when bit 6 is set. */
    return (driver&0x0704)==0x0200 && (!(driver&0x0018) || (driver&0x0040)) &&
           *(volatile const uint32_t *)0x20381de0;
}
#endif
