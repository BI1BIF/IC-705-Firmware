#ifndef IC705_ACARS_PANEL_H
#define IC705_ACARS_PANEL_H

#include <stdint.h>

/* Host calls these on its input/display task. The PCM producer may preempt it. */
unsigned acars_start(void);
void acars_stop(void);
unsigned acars_active(void);
/* Position source 0 is unavailable, 1 is live GPS, and 2 is the manual site. */
void acars_set_site(float latitude, float longitude, unsigned source);
void acars_set_clock(unsigned utc_seconds, unsigned local_seconds);
void acars_feed(const int16_t *pcm, unsigned count, uint32_t now_ms);
unsigned acars_open_list(void);
unsigned acars_touch(unsigned x, unsigned y);
unsigned acars_exit(void);
enum {
    ACARS_MULTI=1, ACARS_AF_LEVEL=2, ACARS_AF_MENU=4, ACARS_TWIN=8,
    ACARS_MULTI_LEFT=361, ACARS_AF_RIGHT=118, ACARS_AF_LEVEL_TOP=214,
    ACARS_AF_MENU_TOP=157, ACARS_TWIN_LEFT=130, ACARS_TWIN_RIGHT=350,
    ACARS_TWIN_TOP=153, ACARS_TWIN_BOTTOM=239
};
unsigned acars_draw(unsigned now_ms, unsigned home_visible, unsigned repaint, unsigned controls);
void acars_705_navigation(void);
void acars_705_pcm(const int16_t *pcm, unsigned count);
void acars_705_quick(unsigned id,unsigned parent);
void acars_705_quick_restore(void);
unsigned acars_705_display(unsigned repaint);
void acars_status(unsigned x);

/* The owner must suspend APRS, including its background beacon timer, before
   returning success. Release occurs after the last PCM callback returns. */
unsigned acars_claim_radio(void);
void acars_release_radio(void);
void acars_list_chrome(unsigned open);
void *acars_alloc(unsigned bytes);
void acars_free(void *memory);

#endif
