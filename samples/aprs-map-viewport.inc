#include "aprs-map-control.h"

#ifdef APRS_MAP_ATLAS
int map_zoom_position(struct map_position *next,int zoom)
{
    int direction=zoom>0 ? 1 : -1;
    int index=zoom>0 ? 0 : (int)level_count-1;
    for (; zoom && (unsigned)index<level_count; index+=direction) {
        const struct level *level=levels+index;
        if ((zoom>0 ? level->zoom<=next->zoom : level->zoom>=next->zoom) ||
            !contains(level,next->x,next->y)) continue;
        next->zoom=level->zoom;
        zoom-=direction;
    }
    return zoom;
}
#endif

void map_next_position(struct map_position *next,int dx,int dy,int zoom)
{
    unsigned unit=1u<<(18-map_view_zoom);
    unsigned x=(map_center_x+(int64_t)dx*unit+WORLD)%WORLD;
    int64_t raw_y=(int64_t)map_center_y+(int64_t)dy*unit;
    unsigned y=raw_y<0 ? 0 : raw_y>=WORLD ? WORLD-1 : raw_y;
#ifdef APRS_MAP_ATLAS
    *next=(struct map_position){x,y,map_view_zoom};
    map_zoom_position(next,zoom);
#else
    unsigned index=level_index;
    while (zoom && level_count) {
        unsigned target=zoom>0 ? index+1 : index-1;
        if (target>=level_count || !contains(levels+target,x,y)) break;
        index=target;
        zoom+=zoom>0 ? -1 : 1;
    }
    *next=(struct map_position){x,y,level_count ? levels[index].zoom : map_view_zoom};
#endif
}

static unsigned map_badge_visible(int x,int y)
{
    return x>=-16 && x<MAP_WIDTH+15 && y>=-15 && y<MAP_HEIGHT+15;
}

unsigned map_station_at(const struct map_position *at,unsigned index,int *x,int *y,char name[10])
{
    if (index>=map_count || markers[index].removed) return 0;
    const struct marker *m=markers+index;
    unsigned shift=18-at->zoom, world=TILE*(1u<<at->zoom);
    *x=(int)(((m->x>>shift)-(at->x>>shift)+world/2)%world)-(int)world/2+MAP_WIDTH/2;
    *y=(int)(m->y>>shift)-(int)(at->y>>shift)+MAP_HEIGHT/2;
    if (!map_badge_visible(*x,*y)) return 0;
    memcpy(name,m->kind ? m->entity : m->owner,10);
    return 1;
}

#ifdef MAP_NATIVE_LABEL_WIDTH
extern unsigned map_text_width(const char *,unsigned,unsigned,unsigned,unsigned);

unsigned map_station_text_width(unsigned index,const char *name)
{
    struct marker *marker=markers+index;
    if (name[0] && !marker->text_width) {
        unsigned count=strlen(name);
        unsigned width=map_text_width(name,count,1,MAP_STATION_FONT,0);
        marker->text_width=width && width<=UINT8_MAX ? width : count*16;
    }
    return name[0] ? marker->text_width : 0;
}
#endif

uint16_t *map_preview_scratch(void) { return bands[0].pixels; }
