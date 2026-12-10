#ifndef APRS_MAP_TEXTURE_H
#define APRS_MAP_TEXTURE_H
#include <stdint.h>

/* Panel task only, with the destination display bank already selected. */
unsigned map_texture_open(unsigned width, unsigned height);
unsigned map_texture_close(void);
unsigned map_texture_draw(unsigned left, unsigned top);
void map_blit(const uint16_t *pixels, unsigned width, unsigned row, unsigned rows);

#endif
