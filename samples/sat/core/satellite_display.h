#ifndef SATELLITE_DISPLAY_H
#define SATELLITE_DISPLAY_H
#include "icap.h"
void satellite_display_begin(Api*);
void satellite_display_pages(const char*,const char*);
void satellite_display_text(const char*);
void satellite_display_end(void);
void satellite_display_poll(void);
const char *satellite_display_debug(unsigned);
#ifdef SAT_DECODE_WINDOW
#define SAT_DISPLAY_TEXT(short_text,long_text) long_text
#define SAT_DISPLAY_CAP 41
void satellite_decode_notice(const char*);
void satellite_decode_finish(int);
void satellite_decode_pass(const char*,uint32_t,uint32_t,uint32_t,int,int);
int satellite_decode_ready(Api*);
void satellite_decode_tracking(const char*,int,int,unsigned,uint32_t,uint32_t,unsigned);
#else
#define SAT_DISPLAY_TEXT(short_text,long_text) short_text
#define SAT_DISPLAY_CAP 21
#endif
#endif
