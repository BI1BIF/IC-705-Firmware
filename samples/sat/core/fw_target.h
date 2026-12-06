#ifndef SAT_FW_TARGET_H
#define SAT_FW_TARGET_H
/* IC-705 E1.40 ICAP build ID is shared; pin callback addresses separately. */
#ifdef SAT_BI1BIF
struct NativeRadioState;
extern int bi_radio_state(void *);
extern int bi_clock(RadioClock *);
extern int bi_selected(void);
#define SAT_FW_NAME "BI1BIF native v1.8.1"
#define SAT_STATE_FN ((uintptr_t)bi_radio_state)
#define SAT_CLOCK_FN ((uintptr_t)bi_clock)
#elif defined(SAT_RADIO_9700)
#define SAT_FW_NAME "9700 v14"
#define SAT_RADIO_ID 0x9700u
#define SAT_BUILD_ID 0x97001710u
#define SAT_STATE_FN 0x207f2875u
#define SAT_CLOCK_FN 0x207f2bd5u
#elif defined(SAT_FW_V14)
#define SAT_FW_NAME "v14"
#define SAT_STATE_FN 0x2037bbc1u
#define SAT_CLOCK_FN 0x2037c017u
#define SAT_STATE_LITERAL_BASE 0x2037bc14u
#define SAT_STATE_LITERAL_VFO 0x2037bc1cu
#else
#define SAT_FW_NAME "v8"
#define SAT_STATE_FN 0x2037bac9u
#define SAT_CLOCK_FN 0x2037bf27u
#define SAT_STATE_LITERAL_BASE 0x2037bb1cu
#define SAT_STATE_LITERAL_VFO 0x2037bb24u
#endif
#ifndef SAT_RADIO_ID
#define SAT_RADIO_ID 0x705u
#ifdef SAT_REGION_J
#define SAT_BUILD_ID 0x0705140au
#else
#define SAT_BUILD_ID 0x07051405u
#endif
#endif
#endif
