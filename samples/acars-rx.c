#include "acars-rx.h"

enum { SYN_SOH = 0x011616, INVERT_SYNC = 0xffffff, MIN_BLOCK = 13, SYNC_BITS = 24 };
enum { STX = 2, ETX = 3, ETB = 23, SAME_FRAME_SAMPLES = 16 };

/* Unit-energy 1200 and 2400 Hz sine templates for each 1/3-sample offset
   between an 8 kHz sample and the end of a 2400 baud symbol. */
static const int16_t tones[3][2][3] = {
    {{62,189,161},{119,119,-193}},
    {{116,197,116},{181,0,-181}},
    {{161,189,62},{193,-119,-119}},
};

static uint16_t bcs(uint16_t crc, unsigned byte)
{
    crc ^= byte;
    for (unsigned i = 0; i < 8; ++i)
        crc = (crc >> 1) ^ ((crc & 1) ? 0x8408 : 0);
    return crc;
}

static unsigned odd_parity(unsigned byte)
{
    byte ^= byte >> 4;
    return (0x6996u >> (byte & 15)) & 1;
}

static int take_bit(struct AcarsLane *lane, unsigned stay)
{
    lane->bit ^= !stay;
    lane->sync = (lane->sync >> 1) | ((uint32_t)lane->bit << (SYNC_BITS-1));
    if (!lane->active) {
        if (lane->sync == SYN_SOH || (lane->sync ^ INVERT_SYNC) == SYN_SOH) {
            lane->invert = lane->sync != SYN_SOH;
            lane->active = 1;
            lane->length = lane->crc = lane->check_bytes = lane->byte = lane->bits = 0;
        }
        return 0;
    }

    lane->byte |= (lane->bit ^ lane->invert) << lane->bits;
    if (++lane->bits != 8)
        return 0;
    const unsigned byte = lane->byte, ch = byte & 127;
    lane->bits = lane->byte = 0;
    lane->crc = bcs(lane->crc, byte);
    if (lane->check_bytes) {
        if (--lane->check_bytes)
            return 0;
        lane->active = 0;
        return lane->crc == 0;
    }

    unsigned pos = lane->length;
    if (!odd_parity(byte) || pos == ACARS_MAX_BLOCK ||
        (pos < MIN_BLOCK-1 && (ch < 32 || ch > 126) && pos != 8 && !(pos == 10 && ch == 127)) ||
        (pos == MIN_BLOCK-1 && ch != STX && ch != ETX && ch != ETB)) {
        lane->active = 0;
        return 0;
    }
    lane->block[lane->length++] = ch;
    if (lane->length >= MIN_BLOCK && (ch == ETX || ch == ETB))
        lane->check_bytes = 2;
    return 0;
}

static int32_t correlate(const int32_t samples[3], const int16_t weights[3])
{
    int32_t v = samples[0]*weights[0] + samples[1]*weights[1] + samples[2]*weights[2];
    return v < 0 ? -v : v;
}

void acars_receive(struct AcarsReceiver *rx, const int16_t *samples, unsigned count,
                   void (*deliver)(void *, const struct AcarsFrame *), void *arg)
{
    for (; count; --count, ++samples) {
        if (++rx->samples >= 4) {
            unsigned phase = rx->phase;
            for (unsigned lag = 0; lag < 3; ++lag) {
                struct AcarsLane *lane = &rx->lanes[phase];
                unsigned stay = correlate(rx->recent, tones[lag][1]) > correlate(rx->recent, tones[lag][0]);
                if (take_bit(lane, stay) &&
                    (!rx->have_frame || rx->samples-rx->last_frame > SAME_FRAME_SAMPLES)) {
                    struct AcarsFrame frame = {rx->samples, lane->length, lane->block};
                    rx->last_frame = rx->samples;
                    rx->have_frame = 1;
                    if (deliver) deliver(arg, &frame);
                }
                phase = phase ? phase-1 : ACARS_PHASES-1;
            }
        }
        rx->dc += *samples - (rx->dc >> 6);
        rx->recent[0] = rx->recent[1];
        rx->recent[1] = rx->recent[2];
        rx->recent[2] = *samples - (rx->dc >> 6);
        rx->phase += 3;
        if (rx->phase >= ACARS_PHASES) rx->phase -= ACARS_PHASES;
    }
}
