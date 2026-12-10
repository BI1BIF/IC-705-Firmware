#ifndef IC705_APRS_IS_H
#define IC705_APRS_IS_H
#include <stdint.h>

enum { APRSIS_LINE = 512, APRSIS_QUEUE = 4 };
enum aprsis_state { IS_OFF, IS_STARTING, IS_DNS, IS_CONNECTING, IS_LOGIN,
                    IS_RECEIVE_ONLY, IS_VERIFIED, IS_RETRY, IS_DRIVER_ERROR, IS_AUTH_ERROR,
                    IS_WAIT_WLAN };
struct aprsis_config {
    char host[64], call[10], passcode[6];
    uint16_t port, radius_km;
    uint32_t interval_ms;
    uint8_t receive, upload;
    char symbol[2], comment[44];
};
struct aprsis_status {
    uint32_t state, received, uploaded, dropped, reconnects;
    int32_t error;
};
extern volatile struct aprsis_status aprsis_status;

/* Settings and line consumption belong to one UI/record task; the worker owns I/O.
   No received line is eligible for RF ACK, auto-answer, or RF->IS forwarding. */
int aprsis_start(const struct aprsis_config *config);
void aprsis_stop(void);
unsigned aprsis_busy(void);
void aprsis_fix(int32_t latitude_e5, int32_t longitude_e5, unsigned valid, unsigned fixed);
unsigned aprsis_next_line(char line[APRSIS_LINE]);
struct popup_packet;
unsigned aprsis_decode(const char *line,struct popup_packet *packet);
unsigned aprsis_config_valid(const struct aprsis_config *config);
#endif
