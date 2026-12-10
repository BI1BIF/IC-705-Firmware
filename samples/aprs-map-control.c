#include "aprs-map-control.h"
#include "aprs-map-texture.h"
#include "map.h"
#include "aprs-j140-popup.h"
#include <string.h>

extern unsigned map_card_stop(void);
#ifdef APRS_MAP_ATLAS
extern unsigned map_card_begin(void), map_card_catalog(void);
extern int map_card_focus(unsigned x,unsigned y,unsigned zoom);
extern unsigned map_card_overview(void);
static unsigned follow_own, wanted_zoom;
#else
extern unsigned map_card_start(void);
#endif
extern void map_host_changed(void);
extern void map_touch_beep(unsigned);

enum { CARD_CLOSED, CARD_LOADING, CARD_READY, CARD_FILE_FAILED, CARD_READ_FAILED, CARD_OUTSIDE };
enum { TAP_NONE, TAP_OPEN, TAP_BACK, TAP_PLUS, TAP_MINUS, TAP_UP, TAP_DOWN,
       TAP_LEFT, TAP_RIGHT, TAP_CENTER };
enum { UPDATES = 8 };

struct update {
    char station[10], latitude[9], longitude[10], entity[10], symbol[2];
    uint8_t source, kind, item, removed, ambiguous;
    uint32_t tick;
};
static struct update updates[UPDATES];
static unsigned read_update, write_update;

static volatile unsigned view, card_state, worker_busy, panel_busy, active_view, texture_view;
static unsigned touch, owns_touch, pressed, request, popup_ready;
static int32_t selected_lat, selected_lon;
static int32_t own_lat, own_lon;
static unsigned anchor_valid, reset_center, own_valid, own_changed;
static int pending_x, pending_y, pending_zoom;

static uint32_t lock(void)
{
    uint32_t flags;
    __asm__ volatile("mrs %0,cpsr\n cpsid i" : "=r"(flags) :: "memory");
    return flags;
}

static void unlock(uint32_t flags)
{
    __asm__ volatile("msr cpsr_c,%0" :: "r"(flags) : "memory");
}

static int bounded(int value, int limit)
{
    return value < -limit ? -limit : value > limit ? limit : value;
}

static unsigned valid_coordinate(int32_t lat, int32_t lon)
{
    return lat >= -90000000 && lat <= 90000000 && lon >= -180000000 && lon <= 180000000;
}

unsigned map_panel_open(enum map_view mode, int32_t lat, int32_t lon)
{
    if ((mode != MAP_VIEW_POPUP && mode != MAP_VIEW_FULL) || !valid_coordinate(lat,lon))
        return 0;
    uint32_t flags = lock();
    selected_lat = lat;
    selected_lon = lon;
    anchor_valid = 1;
    view = mode;
    ++request;
    pending_x = pending_y = pending_zoom = 0;
    popup_ready = 0;
    reset_center = 0;
#ifdef APRS_MAP_ATLAS
    follow_own = 0;
#endif
    card_state = CARD_LOADING;
    unlock(flags);
    map_host_changed();
    return 1;
}

void map_panel_leave(void)
{
    if (!view) return;
    uint32_t flags = lock();
    view = MAP_VIEW_NONE;
    ++request;
    anchor_valid = 0;
    pressed = touch = owns_touch = TAP_NONE;
    unlock(flags);
    map_host_changed();
}

void map_panel_card(unsigned present)
{
    if (!present) map_panel_leave();
}

unsigned map_panel_visible(void)
{
    return view;
}

unsigned map_panel_busy(void)
{
    return view || active_view || texture_view || worker_busy || panel_busy;
}

unsigned map_panel_use_own(int32_t lat, int32_t lon, unsigned valid)
{
    valid = valid && valid_coordinate(lat,lon);
    uint32_t flags = lock();
    unsigned changed = valid != own_valid || (valid && (lat != own_lat || lon != own_lon));
    if (changed) {
        own_lat = lat;
        own_lon = lon;
        own_valid = valid;
        own_changed = 1;
    }
    unlock(flags);
    return changed;
}

void map_panel_offer(const struct popup_packet *packet, unsigned source, uint32_t tick)
{
    if (source != MAP_RF && source != MAP_IS) return;
    if (packet->kind > PERSONAL && !(packet->entity[0] && packet->removed)) return;
    uint32_t flags = lock();
    struct update *slot = updates + write_update % UPDATES;
    memcpy(slot->station,packet->station,sizeof(slot->station));
    memcpy(slot->latitude,packet->latitude,sizeof(slot->latitude));
    memcpy(slot->longitude,packet->longitude,sizeof(slot->longitude));
    memcpy(slot->entity,packet->entity,sizeof(slot->entity));
    memcpy(slot->symbol,packet->symbol,sizeof(slot->symbol));
    slot->source = source;
    slot->kind = packet->kind;
    slot->item = packet->item;
    slot->removed = packet->removed;
    slot->ambiguous = packet->ambiguous;
    slot->tick = tick;
    if (++write_update - read_update > UPDATES) ++read_update;
    unlock(flags);
}

static void consume_updates(void)
{
    struct popup_packet packet = {0};
    for (unsigned n = 0; n < UPDATES; ++n) {
        uint32_t flags = lock();
        if (read_update == write_update) {
            unlock(flags);
            break;
        }
        struct update item = updates[read_update++ % UPDATES];
        unlock(flags);
        memcpy(packet.station,item.station,sizeof(item.station));
        memcpy(packet.latitude,item.latitude,sizeof(item.latitude));
        memcpy(packet.longitude,item.longitude,sizeof(item.longitude));
        memcpy(packet.entity,item.entity,sizeof(item.entity));
        memcpy(packet.symbol,item.symbol,sizeof(item.symbol));
        packet.kind = item.kind;
        packet.item = item.item;
        packet.removed = item.removed;
        packet.ambiguous = item.ambiguous;
        map_packet(&packet,item.source,item.tick);
    }
}

#ifdef APRS_MAP_ATLAS
void map_panel_follow_own(void)
{
    uint32_t flags=lock();
    follow_own=1;
    unlock(flags);
}

static unsigned start_card_map(int32_t lat,int32_t lon,unsigned width,unsigned height)
{
    unsigned x,y;
    wanted_zoom=13;
    return map_project(lat,lon,&x,&y) && map_card_begin() &&
           map_card_focus(x,y,wanted_zoom)>=0 && map_start_projected(x,y,wanted_zoom,width,height);
}

static unsigned update_atlas(int x,int y,int zoom,unsigned recenter,
                             int32_t lat,int32_t lon)
{
    struct map_position next;
    unsigned zoom_before=map_view_zoom;
    map_next_position(&next,x,y,0);
    if (recenter && !map_project(lat,lon,&next.x,&next.y)) return CARD_READY;

    int remaining=map_zoom_position(&next,zoom);
    unsigned overview=map_card_overview();
    unsigned crossing=overview ? remaining>0 : remaining<0;
    unsigned focus=zoom ? next.zoom : wanted_zoom;
    if (crossing) focus=overview ? MAP_ATLAS_DETAIL_ZOOM : MAP_ATLAS_DETAIL_ZOOM-1;
    int result=map_card_focus(next.x,next.y,focus);
    if (result<0) return CARD_FILE_FAILED;
    if (result && crossing && overview!=map_card_overview()) {
        /* The next detent selects the first available level across the gap. */
        next.zoom=overview ? MAP_ATLAS_DETAIL_ZOOM-1 : MAP_ATLAS_DETAIL_ZOOM;
        map_zoom_position(&next,remaining);
        focus=next.zoom;
    }
    if (zoom) wanted_zoom=focus;
    if (!result && next.x==map_center_x && next.y==map_center_y && next.zoom==zoom_before &&
        map_status!=MAP_OUTSIDE) return CARD_READY;
    return map_start_projected(next.x,next.y,result || !zoom ? focus : next.zoom,MAP_WIDTH,MAP_HEIGHT)
        ? CARD_READY : map_status==MAP_OUTSIDE ? CARD_OUTSIDE : CARD_FILE_FAILED;
}
#endif

unsigned map_panel_worker(void)
{
    static unsigned opened_for;
    uint32_t flags = lock();
    if (worker_busy || panel_busy) {
        unlock(flags);
        return 0;
    }
    unsigned target = view, identity = request, recenter = reset_center;
    /* Finish a partly uploaded frame before applying accumulated wheel and station changes. */
    unsigned continuing=target==active_view && identity==opened_for && !recenter &&
                         map_status==MAP_LOADING && map_work_row;
    int x = pending_x, y = pending_y, zoom = pending_zoom;
    int32_t lat = selected_lat, lon = selected_lon, our_lat = own_lat, our_lon = own_lon;
    unsigned have_own = own_valid, changed = own_changed;
#ifdef APRS_MAP_ATLAS
    unsigned following=follow_own;
#endif
    worker_busy = 1;
    if (!continuing) {
        own_changed = reset_center = 0;
        pending_x = pending_y = pending_zoom = 0;
    }
    unlock(flags);

    unsigned result = card_state, work = 0;
    if (!target || identity != opened_for) {
        if (active_view && !map_card_stop()) {
            /* The stock SD handle has not retired. Keep ownership until retry. */
            result = CARD_READ_FAILED;
        } else {
            active_view = MAP_VIEW_NONE;
            result = CARD_CLOSED;
            if (target) {
                opened_for = identity;
                active_view = target;
                unsigned width = target == MAP_VIEW_FULL ? MAP_WIDTH : MAP_POPUP_SIZE;
                unsigned height = target == MAP_VIEW_FULL ? MAP_HEIGHT : MAP_POPUP_SIZE;
#ifdef APRS_MAP_ATLAS
                result = start_card_map(lat,lon,width,height) ? CARD_READY : CARD_FILE_FAILED;
#else
                result = map_card_start() && map_start(lat,lon,13,width,height)
                    ? CARD_READY : CARD_FILE_FAILED;
#endif
                if (map_status == MAP_OUTSIDE) result = CARD_OUTSIDE;
                changed = 1;
            }
        }
    }
#ifdef APRS_MAP_ATLAS
    unsigned atlas_full=target==MAP_VIEW_FULL && target==active_view && map_card_catalog();
    unsigned gps_center=atlas_full && following && have_own && changed;
    if (!continuing && atlas_full && (result==CARD_READY || result==CARD_OUTSIDE) &&
        (x || y || zoom || recenter || gps_center)) {
        result=update_atlas(x,y,zoom,recenter || gps_center,
                            following && have_own ? our_lat : lat,following && have_own ? our_lon : lon);
    }
#endif
    if (result == CARD_READY && target == active_view) {
        if (!continuing) {
            if (changed) map_own(our_lat,our_lon,have_own);
            consume_updates();
#ifdef APRS_MAP_ATLAS
            if (!atlas_full) {
#endif
            if (recenter) map_start(lat,lon,map_view_zoom,MAP_WIDTH,MAP_HEIGHT);
            if (x || y) map_pan(x,y);
            while (zoom > 0) { map_zoom(1); --zoom; }
            while (zoom < 0) { map_zoom(-1); ++zoom; }
#ifdef APRS_MAP_ATLAS
            }
#endif
        }
        work = map_worker();
        if (map_status == MAP_IO_ERROR) result = CARD_READ_FAILED;
    }
    flags = lock();
    unsigned redraw = request == identity && (card_state != result || work);
    if (request == identity) card_state = result;
    worker_busy = 0;
    unlock(flags);
    if (redraw || request != identity) map_host_changed();
    return work || redraw;
}

unsigned map_panel_begin_draw(void)
{
    uint32_t flags = lock();
    if (panel_busy || (worker_busy && !(view == MAP_VIEW_POPUP && popup_ready))) {
        unlock(flags);
        return 0;
    }
    panel_busy = 1;
    unlock(flags);
    return 1;
}

unsigned map_panel_render_owned(void)
{
    unsigned target = view, state = card_state;
    /* A complete popup texture stays valid until this view closes. */
    if (target == MAP_VIEW_POPUP && popup_ready)
        return map_texture_draw(MAP_POPUP_X,MAP_POPUP_Y) ? MAP_PANEL_DRAWN : MAP_PANEL_GRAPHICS;
    if (texture_view != target || !target || state >= CARD_FILE_FAILED) {
        if (!map_texture_close()) return MAP_PANEL_GRAPHICS;
        texture_view = MAP_VIEW_NONE;
    }
    unsigned result = MAP_PANEL_HIDDEN;
    if (target) {
        result = MAP_PANEL_LOADING;
        if (state == CARD_FILE_FAILED) result = MAP_PANEL_FILE;
        if (state == CARD_READ_FAILED) result = MAP_PANEL_READ;
        if (state == CARD_OUTSIDE) result = MAP_PANEL_OUTSIDE;
        if (state == CARD_READY) {
            if (!texture_view) {
                unsigned w = target == MAP_VIEW_FULL ? MAP_WIDTH : MAP_POPUP_SIZE;
                unsigned h = target == MAP_VIEW_FULL ? MAP_HEIGHT : MAP_POPUP_SIZE;
                if (map_texture_open(w,h)) texture_view = target;
            }
            if (texture_view) {
                unsigned band = map_present();
                if (map_texture_draw(target == MAP_VIEW_FULL ? 0 : MAP_POPUP_X,target == MAP_VIEW_FULL ? 0 : MAP_POPUP_Y))
                    result = MAP_PANEL_DRAWN;
                else if (map_status == MAP_COMPLETE)
                    result = MAP_PANEL_GRAPHICS;
                if (band) map_host_changed();
            } else {
                result = MAP_PANEL_GRAPHICS;
            }
        }
    }
    if (target == MAP_VIEW_POPUP) popup_ready = result == MAP_PANEL_DRAWN;
    return result;
}

void map_panel_end_draw(void)
{
    uint32_t flags = lock();
    panel_busy = 0;
    unlock(flags);
}

void map_panel_position(struct map_position *next)
{
    uint32_t flags = lock();
    int x=pending_x, y=pending_y, zoom=pending_zoom;
    unlock(flags);
    map_next_position(next,x,y,zoom);
}

unsigned map_panel_render(void)
{
    if (!map_panel_begin_draw()) return view ? MAP_PANEL_LOADING : MAP_PANEL_HIDDEN;
    unsigned result=map_panel_render_owned();
    map_panel_end_draw();
    return result;
}

static void pan_or_zoom(int x, int y, int zoom)
{
    uint32_t flags = lock();
    if (view == MAP_VIEW_FULL) {
#ifdef APRS_MAP_ATLAS
        if (x || y) follow_own=0;
#endif
        pending_x = bounded(pending_x+x,MAP_WIDTH);
        pending_y = bounded(pending_y+y,272);
        pending_zoom = bounded(pending_zoom+zoom,8);
    }
    unlock(flags);
    map_host_changed();
}

unsigned map_panel_turn(unsigned encoder, int delta)
{
    if (view != MAP_VIEW_FULL || encoder > MAP_ENCODER_MULTI) return 0;
    delta = bounded(delta,8);
    if (delta) pan_or_zoom(encoder == MAP_ENCODER_SQL ? delta*24 : 0,
                           encoder == MAP_ENCODER_PBT ? -delta*24 : 0,
                           encoder == MAP_ENCODER_MULTI ? delta : 0);
    return 1;
}

static unsigned in_rect(unsigned x, unsigned y, unsigned l, unsigned t, unsigned r, unsigned b)
{
    return x >= l && x <= r && y >= t && y <= b;
}

static unsigned action_at(unsigned x, unsigned y)
{
    if (view == MAP_VIEW_POPUP)
        return popup_ready && in_rect(x,y,MAP_POPUP_X,MAP_POPUP_Y,
                                     MAP_POPUP_X+MAP_POPUP_SIZE-1,MAP_POPUP_Y+MAP_POPUP_SIZE-1)
            ? TAP_OPEN : TAP_NONE;
    if (view != MAP_VIEW_FULL) return TAP_NONE;
    if (in_rect(x,y,414,246,474,269)) return TAP_BACK;
    if (in_rect(x,y,MAP_PAD_X,MAP_PLUS_Y,MAP_PAD_X+MAP_PAD_SIZE-1,MAP_PLUS_Y+MAP_PAD_SIZE-1)) return TAP_PLUS;
    if (in_rect(x,y,MAP_PAD_X,MAP_MINUS_Y,MAP_PAD_X+MAP_PAD_SIZE-1,MAP_MINUS_Y+MAP_PAD_SIZE-1)) return TAP_MINUS;
    if (in_rect(x,y,MAP_PAD_X,MAP_UP_Y,MAP_PAD_X+MAP_PAD_SIZE-1,MAP_UP_Y+MAP_PAD_SIZE-1)) return TAP_UP;
    if (in_rect(x,y,MAP_PAD_X,MAP_DOWN_Y,MAP_PAD_X+MAP_PAD_SIZE-1,MAP_DOWN_Y+MAP_PAD_SIZE-1)) return TAP_DOWN;
    if (in_rect(x,y,371,163,401,193)) return TAP_LEFT;
    if (in_rect(x,y,441,163,471,193)) return TAP_RIGHT;
    if (in_rect(x,y,MAP_PAD_X,MAP_CENTER_Y,MAP_PAD_X+MAP_PAD_SIZE-1,MAP_CENTER_Y+MAP_PAD_SIZE-1)) return TAP_CENTER;
    return TAP_NONE;
}

unsigned map_panel_touch(unsigned down, unsigned x, unsigned y)
{
    if (!view && !pressed) return 0;
    unsigned at = action_at(x,y);
    if (down) {
        if (!pressed) {
            pressed = 1;
            touch = at;
            owns_touch = view == MAP_VIEW_FULL || at;
        } else if (at != touch) {
            touch = TAP_NONE;
        }
        return owns_touch;
    }
    if (!pressed) return view == MAP_VIEW_FULL;
    unsigned action = touch, owned = owns_touch;
    touch = pressed = owns_touch = TAP_NONE;
    /* The stock release sample drops the last coordinates and uses a sentinel. */
    if (x<MAP_WIDTH && y<MAP_HEIGHT && (x || y) && action!=at) return owned;
    if (action != TAP_NONE) map_touch_beep(1);
    switch (action) {
    case TAP_OPEN: if (anchor_valid) map_panel_open(MAP_VIEW_FULL,selected_lat,selected_lon); break;
    case TAP_BACK: map_panel_leave(); break;
    case TAP_PLUS: pan_or_zoom(0,0,1); break;
    case TAP_MINUS: pan_or_zoom(0,0,-1); break;
    case TAP_UP: pan_or_zoom(0,-24,0); break;
    case TAP_DOWN: pan_or_zoom(0,24,0); break;
    case TAP_LEFT: pan_or_zoom(-24,0,0); break;
    case TAP_RIGHT: pan_or_zoom(24,0,0); break;
    case TAP_CENTER: {
        uint32_t flags = lock();
        reset_center = 1;
#ifdef APRS_MAP_ATLAS
        follow_own=1;
#endif
        unlock(flags);
        map_host_changed();
        break;
    }
    }
    return owned;
}
