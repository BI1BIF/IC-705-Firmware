/* The radio UI owns live inputs. Only map_file_worker enters the map SD adapter. */
#include "aprs-map-control.h"
#include "aprs-j140-popup.h"
#include "map.h"
#include <string.h>

extern uint8_t *net_aprs_loaded;
extern uint32_t is_now(void), is_lock(void);
extern void is_unlock(uint32_t), is_sleep(unsigned), is_finish(volatile unsigned *);
extern unsigned is_thread(const uintptr_t *), net_gps_valid(void);
extern void net_lat(char *, unsigned), net_lon(char *, unsigned);
extern struct output_frame map_rf_prefix[];

static volatile unsigned task_active;
static const uint8_t *rf_module;
static unsigned rf_cursor;
static uint32_t next_gps;
static int32_t gps_lat, gps_lon;
static unsigned gps_valid;
static unsigned popup_open_failed;
static unsigned open_view(enum map_view view, int32_t lat, int32_t lon);
unsigned map_live_open_location(const struct popup_packet *, unsigned, enum map_view);

static unsigned mounted(void)
{
    unsigned state = *(volatile const uint8_t *)0x20380172;
    return state == 3 || state == 4;
}

static unsigned transmitting(void)
{
    return (*(volatile const uint8_t *)0x203809a1 & 0x10) != 0;
}

const struct popup_packet *map_live_popup(void)
{
    const uint8_t *base = net_aprs_loaded;
    if (!base || !base[MAP_RF_POPUP_OWNED] || *(volatile const uint8_t *)0x203807dd != 13 ||
        *(volatile const uint8_t *)0x203807de != 0 || *(volatile const uint16_t *)0x203e1a28)
        return 0;
    return (const struct popup_packet *)(base+MAP_RF_POPUP_PACKET);
}

void map_host_changed(void)
{
    uint32_t flags = is_lock();
    if (!map_panel_visible()) *(volatile uint8_t *)0x20380c98 |= 1;
    *(volatile uint8_t *)0x203806f7 |= 0x40;
    is_unlock(flags);
}

/* Packet fields use DDMM.hhN / DDDMM.hhE. Native GPS has four fractional
   minute digits and no decimal separator. Convert both to the map's units. */
static unsigned position(const char *text, unsigned width, unsigned short_form, int32_t *out)
{
    unsigned degrees = 0, minutes = 0, fraction = short_form ? 2 : 4;
    unsigned index = 0;
    for (unsigned n = 0; n < width + 2 + fraction; ++n) {
        if (short_form && n == width+2 && text[index++] != '.') return 0;
        unsigned digit = (unsigned)text[index++] - '0';
        if (digit > 9) return 0;
        if (n < width) degrees = degrees*10+digit;
        else minutes = minutes*10+digit;
    }
    unsigned limit = width == 2 ? 90 : 180;
    if (degrees > limit || (degrees == limit && minutes) ||
        minutes >= (short_form ? 6000u : 600000u)) return 0;
    char h = text[index];
    if (h != (width == 2 ? 'N' : 'E') && h != (width == 2 ? 'S' : 'W')) return 0;
    unsigned value = degrees*1000000 + (minutes*(short_form ? 1000 : 10)+3)/6;
    *out = h == 'S' || h == 'W' ? -(int32_t)value : (int32_t)value;
    return 1;
}

static void read_gps(void)
{
    char lat[9], lon[10];
    uint32_t flags = is_lock();
    unsigned source = *(volatile const uint8_t *)0x203eb16c;
    unsigned valid = source == 2 || (source == 1 && net_gps_valid() &&
        *(volatile const uint8_t *)0x2038130e > 115);
    if (valid) {
        net_lat(lat,source == 2);
        net_lon(lon,source == 2);
    }
    is_unlock(flags);
    gps_valid = valid && position(lat,2,0,&gps_lat) && position(lon,3,0,&gps_lon);
    map_panel_use_own(gps_lat,gps_lon,gps_valid);
}

static unsigned read_rf_frame(struct output_frame *out)
{
    unsigned found = 0;
    uint32_t flags = is_lock();
    const uint8_t *base = net_aprs_loaded;
    unsigned count = base ? *(const uint32_t *)(base+MAP_RF_COUNT) : 0;
    if (base != rf_module || !base || count-rf_cursor > UINT32_MAX/2) {
        rf_module = base;
        rf_cursor = count;
    }
    if (base && !base[MAP_RF_LOADING] && count != rf_cursor) {
        if (count-rf_cursor > RECORD_SLOTS) rf_cursor = count-RECORD_SLOTS;
        unsigned slot = rf_cursor % RECORD_SLOTS;
        const struct output_frame *frame;
        if (slot < MAP_RF_PREFIX_SLOTS) frame = map_rf_prefix+slot;
        else if (slot < MAP_RF_LAST_START) {
            frame = *(struct output_frame *const *)(base+MAP_RF_MIDDLE);
            if (frame) frame += slot-MAP_RF_PREFIX_SLOTS;
        } else {
            frame = *(struct output_frame *const *)(base+MAP_RF_LAST);
            if (frame) frame += slot-MAP_RF_LAST_START;
        }
        unsigned committed = *(const uint32_t *)(base+MAP_RF_ARRIVAL+slot*12);
        if (frame && committed == rf_cursor+1 && frame->length >= 18 && frame->length <= FRAME_MAX) {
            *out = *frame;
            found = 1;
        }
        ++rf_cursor;
    }
    is_unlock(flags);
    return found;
}

void map_live_poll(void)
{
    map_panel_card(mounted());
    if (transmitting()) map_panel_leave();
    const struct popup_packet *popup = map_live_popup();
    if (!popup) {
        popup_open_failed = 0;
        if (map_panel_visible() == MAP_VIEW_POPUP) map_panel_leave();
    } else if (!popup_open_failed && !map_panel_visible() && mounted() && !transmitting()) {
        /* A successful view owns its lifetime. BACK can reveal the same report. */
        popup_open_failed = !map_live_open_location(popup,MAP_RF,MAP_VIEW_POPUP);
    }
    uint32_t now = is_now();
    if ((int32_t)(now-next_gps) >= 0) {
        next_gps = now+500;
        read_gps();
    }
    struct output_frame frame;
    for (unsigned n = 0; n < 2 && read_rf_frame(&frame); ++n) {
        struct popup_packet packet;
        aprs_parse_packet(&packet,&frame);
        map_panel_offer(&packet,MAP_RF,now);
    }
}

static void map_file_worker(void)
{
    while (map_panel_visible() || map_panel_busy()) {
        unsigned work = map_panel_worker();
        is_sleep(work ? 3 : map_status==MAP_LOADING ? 8 : 30);
    }
    is_finish(&task_active);
}

static unsigned open_view(enum map_view view, int32_t lat, int32_t lon)
{
    static const uintptr_t task[] = {(uintptr_t)map_file_worker,0xeb,1,4096};
    if (!mounted() || transmitting() || !map_panel_open(view,lat,lon)) return 0;
    if (!task_active) {
        task_active = 1;
        if (!is_thread(task)) {
            task_active = 0;
            map_panel_leave();
            return 0;
        }
    }
    return 1;
}

unsigned map_live_open_home(void)
{
    read_gps();
    unsigned opened=gps_valid && open_view(MAP_VIEW_FULL,gps_lat,gps_lon);
#ifdef APRS_MAP_ATLAS
    if (opened) map_panel_follow_own();
#endif
    return opened;
}

unsigned map_live_open_location(const struct popup_packet *packet, unsigned source, enum map_view view)
{
    int32_t lat, lon;
    if (packet->kind > PERSONAL || !position(packet->latitude,2,1,&lat) ||
        !position(packet->longitude,3,1,&lon)) return 0;
    map_panel_offer(packet,source,is_now());
    return open_view(view,lat,lon);
}

unsigned map_live_busy(void)
{
    return task_active || map_panel_busy();
}
