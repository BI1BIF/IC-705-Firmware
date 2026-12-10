#ifndef APRS_MAP_CONTROL_H
#define APRS_MAP_CONTROL_H

#include <stdint.h>

enum map_view { MAP_VIEW_NONE, MAP_VIEW_POPUP, MAP_VIEW_FULL };
enum map_panel_encoder { MAP_ENCODER_PBT, MAP_ENCODER_SQL, MAP_ENCODER_MULTI };
enum map_panel_result { MAP_PANEL_HIDDEN, MAP_PANEL_LOADING, MAP_PANEL_DRAWN,
                        MAP_PANEL_FILE, MAP_PANEL_READ, MAP_PANEL_GRAPHICS, MAP_PANEL_OUTSIDE };
enum { MAP_POPUP_X=66, MAP_POPUP_Y=61, MAP_POPUP_SIZE=84 };
enum { MAP_STATION_FONT=12 };
enum { MAP_PAD_X=406, MAP_PAD_SIZE=31, MAP_PLUS_Y=39, MAP_MINUS_Y=76,
       MAP_UP_Y=128, MAP_CENTER_Y=163, MAP_DOWN_Y=198 };
struct popup_packet;
struct map_position { unsigned x,y,zoom; };

/* Predicted viewport for the current encoder input, with the same bounds as the SD worker. */
void map_next_position(struct map_position *,int dx,int dy,int zoom);
#ifdef APRS_MAP_ATLAS
enum { MAP_ATLAS_DETAIL_ZOOM=9 };
/* Return the detents that need a different map file. */
int map_zoom_position(struct map_position *,int zoom);
#endif
unsigned map_station_at(const struct map_position *,unsigned index,int *x,int *y,char name[10]);
#ifdef MAP_NATIVE_LABEL_WIDTH
unsigned map_station_text_width(unsigned index,const char *name);
#endif
void map_panel_position(struct map_position *);
unsigned map_scale_at(const struct map_position *,unsigned pixels);
uint16_t *map_preview_scratch(void);

/* UI task. Coordinates are WGS84 millionths of a degree. */
unsigned map_panel_open(enum map_view, int32_t lat, int32_t lon);
#ifdef APRS_MAP_ATLAS
void map_panel_follow_own(void);
#endif
void map_panel_leave(void);
void map_panel_card(unsigned present);
unsigned map_panel_visible(void);
unsigned map_panel_busy(void);
unsigned map_panel_render(void);
unsigned map_panel_begin_draw(void);
unsigned map_panel_render_owned(void);
void map_panel_end_draw(void);
unsigned map_panel_turn(unsigned encoder, int delta);
unsigned map_panel_touch(unsigned down, unsigned x, unsigned y);
unsigned map_panel_use_own(int32_t lat, int32_t lon, unsigned valid);
void map_panel_offer(const struct popup_packet *, unsigned source, uint32_t tick);

/* Run one bounded unit on the file worker. It can block in a stock SD call. */
unsigned map_panel_worker(void);

#endif
