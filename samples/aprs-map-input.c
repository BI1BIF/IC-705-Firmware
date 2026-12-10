#include "aprs-map-control.h"

/* Exact producer/previous byte pair checked against both regional handlers. */
unsigned map_host_encoder(unsigned knob)
{
    if (knob > MAP_ENCODER_MULTI || map_panel_visible() != MAP_VIEW_FULL) return 0;
    volatile uint8_t *sample = (volatile uint8_t *)0x203e1f2b + knob;
    volatile uint8_t *previous = (volatile uint8_t *)0x203e1f18 + knob;
    unsigned value = *sample;
    int delta = (int8_t)(value - *previous);
    if (!map_panel_turn(knob,delta)) return 0;
    *previous = value;
    return 1;
}
