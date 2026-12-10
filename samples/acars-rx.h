#ifndef IC705_ACARS_RX_H
#define IC705_ACARS_RX_H

#include <stdint.h>

enum { ACARS_INPUT_HZ = 8000, ACARS_PHASES = 10, ACARS_MAX_BLOCK = 256 };

struct AcarsLane {
    uint32_t sync;
    uint16_t length, crc;
    uint8_t bit, bits, byte, active, invert, check_bytes;
    uint8_t block[ACARS_MAX_BLOCK];
};

struct AcarsReceiver {
    struct AcarsLane lanes[ACARS_PHASES];
    int32_t dc;
    int32_t recent[3];
    uint32_t samples, last_frame;
    uint8_t phase, have_frame;
};

struct AcarsFrame {
    uint32_t end_sample;
    uint16_t length;    /* Header and payload through ETX or ETB. */
    const uint8_t *bytes; /* Seven-bit bytes, valid only inside the callback. */
};

/* Zero the receiver before first use or on a discontinuity. Feed 8 kHz mono
   AM-demodulated audio. A callback is made only after parity and CRC pass. */
void acars_receive(struct AcarsReceiver *, const int16_t *, unsigned,
                   void (*)(void *, const struct AcarsFrame *), void *);

#endif
