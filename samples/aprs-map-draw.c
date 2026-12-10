#include "aprs-map-control.h"
#include "aprs-j140-popup.h"
#include "aprs-direction.h"
#include "map.h"
#include <string.h>

extern unsigned map_on_screen(unsigned, unsigned), map_off_screen(unsigned, unsigned);
extern unsigned map_display(void), map_offscreen(void);
extern unsigned map_egl_display(void), map_egl_context(void), map_egl_surface(unsigned);
extern unsigned map_egl_current(unsigned,unsigned,unsigned,unsigned);
extern const uint16_t **map_target_address(unsigned);
extern unsigned vg_create(int,int,int,int), vg_get_error(void);
extern void vg_destroy(unsigned), vg_draw(unsigned), vg_load_matrix(const float *), vg_get_matrix(float *);
extern void vg_upload(unsigned,const void *,int,int,int,int,int,int);
extern void map_text(unsigned, unsigned, const char *, unsigned, unsigned, unsigned,
                     unsigned, const uint16_t *, unsigned, unsigned);
extern void map_color_set(unsigned,unsigned,const float *), map_color_get(unsigned,unsigned,float *);
extern void map_clear(int,int,int,int), vg_finish(void);
extern int vg_get_i(unsigned);
extern void vg_set_i(unsigned,int);
extern void map_native_pixels(const uint16_t *,int,unsigned,int,int,int,int);
extern const struct popup_packet *map_live_popup(void);
extern unsigned map_live_busy(void);
extern unsigned map_text_width(const char *,unsigned,unsigned,unsigned,unsigned);
struct point { uint16_t x,y; };
extern void map_dial_mask(unsigned,unsigned,unsigned,unsigned,const struct point *,unsigned);
extern void map_dial_image(unsigned,unsigned,unsigned,const struct point *);
enum { UI_LAYER=18, POPUP_RECT=0, DIAL_LEFT=62, DIAL_TOP=57 };
#define DIAL_MASK map_dial_mask
#define DIAL_IMAGE map_dial_image
#include "aprs-stock-dial.h"
extern void map_host_changed(void);
extern uint8_t *net_aprs_loaded;
#ifdef APRS_MAP_ATLAS
extern unsigned map_card_catalog(void);
#endif

static const float black[4]={.02f,.035f,.04f,1};
#ifndef MAP_RF_ICON
static const float outline[4]={.53f,.62f,.64f,1};
#endif
static const float white[4]={.91f,.95f,.95f,1};
static const float popup_background[4]={0,0,0,1};
enum { VG_SCISSORING=0x1131 };
static unsigned painted_outputs, canvas_generation, full_active;
static unsigned published_generation, published_result, pending_outputs;
static const uint16_t *draw_canvas;

unsigned map_draw_busy(void) { return painted_outputs; }

static void fill(const float color[4],unsigned x,unsigned y,unsigned w,unsigned h)
{
    map_color_set(0x1121,4,color);
    map_clear(x,272-y-h,w,h);
}

static void label(const char *s,unsigned x,unsigned y,unsigned size,unsigned centered)
{
    unsigned count=strlen(s);
    const uint16_t shadow[]={x+1,y+1},point[]={x,y};
    map_text(18,0,s,count,1,size,0,shadow,centered,0);
    map_text(18,0,s,count,1,size,15,point,centered,0);
}

#ifdef MAP_RF_ICON
static void rounded_button(unsigned x,unsigned y,unsigned w,unsigned h,unsigned on_map);
#endif

static void button(unsigned x,unsigned y,unsigned w,unsigned h,const char *s,unsigned on_map)
{
#ifdef MAP_RF_ICON
    rounded_button(x,y,w,h,on_map);
#else
    (void)on_map;
    fill(outline,x,y,w,1);
    fill(outline,x,y+h-1,w,1);
    fill(outline,x,y,1,h);
    fill(outline,x+w-1,y,1,h);
#endif
    label(s,x+w/2,y+h/2+5,15,1);
}

static void scale_bar(const struct map_position *position)
{
    enum { width=68, x=11, y=233 };
    unsigned metres=map_scale_at(position,width);
    unsigned km=metres>=1000, value=km ? (metres+50)/100 : metres;
    char text[12], reversed[6];
    unsigned n=0,k=0;
    if (km) value/=10;
    do { reversed[k++]='0'+value%10;value/=10; } while(value);
    while(k)text[n++]=reversed[--k];
    if (km && ((metres+50)/100)%10) {
        text[n++]='.';
        text[n++]='0'+((metres+50)/100)%10;
    }
    text[n++]=' ';
    if (km)text[n++]='k';
    text[n++]='m';text[n]=0;
    label(text,x,226,13,0);
    fill(black,x,y-1,width+1,3);
    fill(white,x,y,width,1);
    fill(white,x,y-3,1,4);
    fill(white,x+width-1,y-3,1,4);
}

#ifdef MAP_RF_ICON
enum { APRS_MARKER_SIZE=24, BUTTON_PIXELS=61*24 };

/* Keep the shared panel rendering scratch off the stock UI stack. */
static union {
    struct {
        uint16_t backdrop[APRS_MARKER_SIZE*APRS_MARKER_SIZE];
        uint16_t dark[APRS_MARKER_SIZE*APRS_MARKER_SIZE];
        uint16_t light[APRS_MARKER_SIZE*APRS_MARKER_SIZE];
    } icon;
    uint16_t button[BUTTON_PIXELS];
} pixels __attribute__((aligned(32)));

static __attribute__((noinline)) void map_sync_canvas_span(const volatile uint16_t *row,unsigned width)
{
    uintptr_t end=(uintptr_t)(row+width);
    for (uintptr_t line=(uintptr_t)row&~(uintptr_t)31;line<end;line+=32)
        __asm__ volatile("mcr p15,0,%0,c7,c6,1" :: "r"(line) : "memory");
    __asm__ volatile("dsb sy" ::: "memory");
}

static void submit_canvas_patch(const uint16_t *source,unsigned left,unsigned top,unsigned width,unsigned height)
{
    uintptr_t end=(uintptr_t)(source+width*height);
    for (uintptr_t line=(uintptr_t)source;line<end;line+=32)
        __asm__ volatile("mcr p15,0,%0,c7,c10,1" :: "r"(line) : "memory");
    __asm__ volatile("dsb sy" ::: "memory");
    map_native_pixels(source+(height-1)*width,-2*(int)width,3,left,272-top-height,width,height);
    vg_finish();
}

static unsigned round_inset(unsigned row,unsigned height,unsigned flush_top)
{
    static const uint8_t insets[]={3,2,1,1};
    if (flush_top && row<height/2) return 0;
    unsigned from_edge=row<height/2 ? row : height-1-row;
    return from_edge<sizeof(insets) ? insets[from_edge] : 0;
}

static uint16_t button_tint(unsigned under,unsigned shade,unsigned alpha)
{
    unsigned red=(((under>>11)*(8-alpha)+(shade>>11)*alpha+4)>>3);
    unsigned green=((((under>>5)&63)*(8-alpha)+((shade>>5)&63)*alpha+4)>>3);
    unsigned blue=(((under&31)*(8-alpha)+(shade&31)*alpha+4)>>3);
    return (red<<11)|(green<<5)|blue;
}

enum map_box_style { MAP_BOX_CONTROL, MAP_BOX_TITLE, MAP_BOX_STATION };

static int clamp(int value,int low,int high)
{
    return value<low ? low : value>high ? high : value;
}

static void rounded_box(int left,int top,unsigned width,unsigned height,unsigned on_map,enum map_box_style style)
{
    unsigned x0=clamp(left,0,480), y0=clamp(top,0,272);
    unsigned x1=clamp(left+(int)width,0,480), y1=clamp(top+(int)height,0,272);
    if (x0==x1 || y0==y1) return;
    unsigned span_width=x1-x0, flush_top=style==MAP_BOX_TITLE;
    const volatile uint16_t *behind=on_map ? draw_canvas : 0;
    if (behind) {
        behind+=y0*480+x0;
        vg_finish();
    }
    for (unsigned start=y0;start<y1;) {
        unsigned rows=y1-start;
        if (rows>BUTTON_PIXELS/span_width) rows=BUTTON_PIXELS/span_width;
        for (unsigned r=0;r<rows;++r) {
            unsigned row=(int)(start+r)-top;
            const volatile uint16_t *span=behind ? behind+(start+r-y0)*480 : 0;
            if (span) map_sync_canvas_span(span,span_width);
            unsigned cut=round_inset(row,height,flush_top);
            unsigned inner=row && row+1<height ? 1+round_inset(row-1,height-2,flush_top) :
                           !row && flush_top ? 1 : width;
            for (unsigned k=0;k<span_width;++k) {
                unsigned x=(int)(x0+k)-left;
                unsigned under=span ? span[k] : 0x0041;
                if (x>=cut && x+cut<width) {
                    unsigned edge=x<inner || x+inner>=width;
                    if (style==MAP_BOX_STATION) under=button_tint(under,0x10a4,6);
                    else under=button_tint(under,edge ? 0x8492 : 0x1906,edge ? 4 : 5);
                }
                pixels.button[r*span_width+k]=under;
            }
        }
        submit_canvas_patch(pixels.button,x0,start,span_width,rows);
        start+=rows;
    }
}

static void rounded_button(unsigned left,unsigned top,unsigned width,unsigned height,unsigned on_map)
{
    rounded_box(left,top,width,height,on_map,MAP_BOX_CONTROL);
}

static void capture_marker(const volatile uint16_t *canvas,uint16_t *target)
{
    vg_finish();
    for (unsigned row=0;row<APRS_MARKER_SIZE;++row,canvas+=480) {
        map_sync_canvas_span(canvas,APRS_MARKER_SIZE);
        for (unsigned x=0;x<APRS_MARKER_SIZE;++x) *target++=canvas[x];
    }
}

static unsigned blend_channel(unsigned dark,unsigned light,unsigned map,unsigned maximum)
{
    return dark+(light>dark ? (map*(light-dark)+maximum/2)/maximum : 0);
}

static void draw_station_icon(const uint8_t *base,const uint16_t *canvas,
                              uint16_t symbol,int left,int top)
{
    int x0=clamp(left,0,480), y0=clamp(top,0,272);
    int x1=clamp(left+APRS_MARKER_SIZE,0,480), y1=clamp(top+APRS_MARKER_SIZE,0,272);
    if (x0==x1 || y0==y1) return;
    int scratch_x=clamp(left,0,480-APRS_MARKER_SIZE), scratch_y=clamp(top,0,272-APRS_MARKER_SIZE);
    unsigned width=x1-x0,height=y1-y0;
    unsigned clipped=width!=APRS_MARKER_SIZE || height!=APRS_MARKER_SIZE;
    uint16_t *backdrop=pixels.icon.backdrop,*dark=pixels.icon.dark,*light=pixels.icon.light;
    const volatile uint16_t *tile=canvas+scratch_y*480+scratch_x;
    void (*draw)(uint16_t,unsigned,unsigned,uint16_t)=(void *)(base+MAP_RF_ICON);
    capture_marker(tile,backdrop);
    /* The two mattes expose the stock artwork's coverage without changing its palette. */
    draw(symbol,scratch_x,scratch_y,0);
    capture_marker(tile,dark);
    draw(symbol,scratch_x,scratch_y,0xffff);
    if (clipped) {
        /* Stock icon blits require an in-bounds tile. Restore it before the clipped composite. */
        capture_marker(tile,light);
        submit_canvas_patch(backdrop,scratch_x,scratch_y,APRS_MARKER_SIZE,APRS_MARKER_SIZE);
    } else vg_finish();
    const volatile uint16_t *dest=canvas+y0*480+x0;
    for (unsigned row=0;row<height;++row,dest+=480) {
        map_sync_canvas_span(dest,width);
        for (unsigned x=0;x<width;++x) {
            unsigned at=(row+y0-top)*APRS_MARKER_SIZE+x+x0-left;
            unsigned lo=dark[at],hi=clipped ? light[at] : dest[x];
            unsigned behind=clipped ? dest[x] : backdrop[at];
            unsigned red=blend_channel(lo>>11,hi>>11,behind>>11,31);
            unsigned green=blend_channel((lo>>5)&63,(hi>>5)&63,(behind>>5)&63,63);
            unsigned blue=blend_channel(lo&31,hi&31,behind&31,31);
            backdrop[row*width+x]=(red<<11)|(green<<5)|blue;
        }
    }
    submit_canvas_patch(backdrop,x0,y0,width,height);
}

static void station_labels(const struct map_position *position)
{
    enum { PAD=3, RIGHT_PAD=6, RADIUS=APRS_MARKER_SIZE/2, HEIGHT=APRS_MARKER_SIZE+2*PAD };
    const uint8_t *base=net_aprs_loaded;
    const uint16_t *canvas=draw_canvas;
    for (unsigned i=map_count;i--;) {
        int x,y;
        char name[10];
        if (!map_station_at(position,i,&x,&y,name)) continue;
        uint16_t symbol=map_station_symbol(i);
        int left=x-RADIUS-PAD, text_x=x+RADIUS+PAD+1;
#ifdef MAP_NATIVE_LABEL_WIDTH
        unsigned width=map_station_text_width(i,name);
#else
        unsigned width=strlen(name)*12;
#endif
        rounded_box(left,y-RADIUS-PAD,text_x-left+width+RIGHT_PAD,HEIGHT,1,MAP_BOX_STATION);
        if (base && canvas && symbol) {
            draw_station_icon(base,canvas,symbol,x-RADIUS,y-RADIUS);
        } else {
            static const float green[4]={.19f,.85f,.30f,1};
            for (int r=0;r<4;++r) {
                int l=clamp(x-r,0,480), right=clamp(x+r+1,0,480), row=y+r-2;
                if (l<right && row>=0 && row<272) fill(green,l,row,right-l,1);
            }
        }
        if (text_x<480 && y>=-4) label(name,text_x,y+4,MAP_STATION_FONT,0);
    }
}
#else
static void station_labels(const struct map_position *position)
{
    (void)position;
    struct box { int left,top,right,bottom; };
    struct box occupied[MAP_STATIONS+5]={
        {174,0,305,24},{0,25,29,60},{0,211,82,270},{368,30,479,231},{408,241,479,271}
    };
    unsigned placed=5;
    for (unsigned i=map_count;i--;) {
        int x,y;
        char name[10];
        if (!map_station_label(i,&x,&y,name)) continue;
        int width=(int)strlen(name)*7+2;
        const int left[]={x+7,x-width-7,x+7,x-width-7};
        const int baseline[]={y-2,y-2,y+12,y+12};
        for (unsigned slot=0;slot<4;++slot) {
            struct box next={left[slot],baseline[slot]-11,left[slot]+width,baseline[slot]+2};
            if (next.left<2 || next.right>478 || next.top<2 || next.bottom>270) continue;
            unsigned hit=0;
            for (unsigned j=0;j<placed;++j) {
                struct box old=occupied[j];
                if (next.left<old.right && next.right>old.left &&
                    next.top<old.bottom && next.bottom>old.top) { hit=1;break; }
            }
            if (hit) continue;
            label(name,next.left,baseline[slot],12,0);
            occupied[placed++]=next;
            break;
        }
    }
}
#endif

static void popup_arrow(unsigned compass)
{
    const struct popup_packet *popup=map_live_popup();
    const uint8_t *base=net_aprs_loaded;
    if (!popup || !base) return;
    uint32_t direction=0;
    ((uint16_t (*)(const struct popup_packet *,uint32_t *))(base+MAP_RF_DISTANCE))(popup,&direction);
    char lat[9],lon[10],value[16];
    const char *coords[]={popup->latitude,popup->longitude,lat,lon};
    ((unsigned (*)(char *,char *))(base+MAP_RF_LOCAL_POSITION))(lat,lon);
    unsigned metres;
    int bearing=-1;
    ((int (*)(const char **,unsigned,unsigned *,int *))(base+MAP_RF_GEOMETRY))(coords,1,&metres,&bearing);
    if (compass) {
        map_off_screen(map_offscreen(),18);
        fill(popup_background,60,55,96,99);
        dial_face(bearing);
        vg_finish();
        const uint16_t *canvas=*map_target_address(18);
        for (unsigned row=55;row<154;++row) map_sync_canvas_span(canvas+row*480+60,96);
        map_on_screen(map_display(),*(volatile uint8_t *)0x20380cbc&1u);
        map_native_pixels(canvas+(55+99-1)*480+60,-960,3,60,272-55-99,96,99);
    }
    if (direction<1 || direction>8 || bearing<0) return;
    static const char *const names[]={"N","NE","E","SE","S","SW","W","NW"};
    value[0]='0'+bearing/100;value[1]='0'+bearing/10%10;value[2]='0'+bearing%10;
    value[3]='\xdf';value[4]=' ';
    strcpy(value+5,names[direction-1]);
    map_off_screen(map_offscreen(),18);
    unsigned width=map_text_width(value,strlen(value),1,15,0);
    map_on_screen(map_display(),*(volatile uint8_t *)0x20380cbc&1u);
    unsigned left=148-width-3-APRS_DIRECTION_SIZE;
    uint16_t image[APRS_DIRECTION_SIZE][APRS_DIRECTION_SIZE] __attribute__((aligned(32)));
    aprs_direction_pixels(&image[0][0],direction,0);
    for (uintptr_t p=(uintptr_t)image;p<(uintptr_t)(image+APRS_DIRECTION_SIZE);p+=32)
        __asm__ volatile("mcr p15,0,%0,c7,c10,1" :: "r"(p) : "memory");
    __asm__ volatile("dsb sy" ::: "memory");
    enum { ARROW_TOP=APRS_POPUP_BEARING_CENTER-APRS_DIRECTION_SIZE/2+2 };
    map_native_pixels(image[APRS_DIRECTION_SIZE-1],-2*APRS_DIRECTION_SIZE,
                      3,left,272-ARROW_TOP-APRS_DIRECTION_SIZE,APRS_DIRECTION_SIZE,APRS_DIRECTION_SIZE);
}

static void popup_map_border(unsigned drawn)
{
    enum { left=60, top=56, right=156, bottom=152 };
    if (!drawn) {
        fill(popup_background,left,top,right-left,bottom-top);
        return;
    }
    fill(popup_background,left,top,right-left,MAP_POPUP_Y-top);
    fill(popup_background,left,MAP_POPUP_Y,MAP_POPUP_X-left,MAP_POPUP_SIZE);
    fill(popup_background,MAP_POPUP_X+MAP_POPUP_SIZE,MAP_POPUP_Y,
         right-MAP_POPUP_X-MAP_POPUP_SIZE,MAP_POPUP_SIZE);
    fill(popup_background,left,MAP_POPUP_Y+MAP_POPUP_SIZE,right-left,bottom-MAP_POPUP_Y-MAP_POPUP_SIZE);
    static const uint8_t inset[]={4,2,1,1};
    for (unsigned row=0;row<sizeof inset;++row) {
        unsigned cut=inset[row], right=MAP_POPUP_X+MAP_POPUP_SIZE-cut;
        unsigned top=MAP_POPUP_Y+row, bottom=MAP_POPUP_Y+MAP_POPUP_SIZE-1-row;
        fill(popup_background,MAP_POPUP_X,top,cut,1);
        fill(popup_background,right,top,cut,1);
        fill(popup_background,MAP_POPUP_X,bottom,cut,1);
        fill(popup_background,right,bottom,cut,1);
    }
}

#if defined(MAP_RF_ICON) && defined(APRS_POPUP_NAME_BELOW)
extern const uint8_t *map_popup_caption(void);

static void popup_caption(void)
{
    enum { WIDTH=80, HEIGHT=14, PLANE=WIDTH/8*HEIGHT };
    const uint8_t *name=map_popup_caption();
    if (!name) return;
    for (unsigned i=0;i<WIDTH*HEIGHT;++i) {
        unsigned bit=0x80u>>(i%8), byte=i/8;
        pixels.button[i]=name[PLANE+byte]&bit ? 0xef3c : name[byte]&bit ? 0x2104 : 0;
    }
    submit_canvas_patch(pixels.button,MAP_POPUP_X+2,MAP_POPUP_Y+MAP_POPUP_SIZE+1,WIDTH,HEIGHT);
}
#endif

static void full_controls(unsigned result,const struct map_position *position)
{
    unsigned on_map=result==MAP_PANEL_DRAWN;
    if (on_map) station_labels(position);
#ifdef MAP_RF_ICON
    rounded_box(174,0,132,26,on_map,MAP_BOX_TITLE);
#endif
    label("APRS MAP",240,19,17,1);
    if (result == MAP_PANEL_LOADING) label("LOADING MAP",414,19,13,1);
    else if (result != MAP_PANEL_DRAWN) {
        const char *message = "MAP UNAVAILABLE";
        if (result == MAP_PANEL_FILE) message = "CHECK BEIJING.MAP";
        if (result == MAP_PANEL_READ) message = "MAP SD READ FAILED";
        if (result == MAP_PANEL_GRAPHICS) message = "MAP GRAPHICS ERROR";
        if (result == MAP_PANEL_OUTSIDE) message = "OUTSIDE BEIJING MAP";
#ifdef APRS_MAP_ATLAS
        if (map_card_catalog()) {
            if (result == MAP_PANEL_FILE) message = "CHECK SD MAP FILES";
            if (result == MAP_PANEL_OUTSIDE) message = "OUTSIDE MAP COVERAGE";
        }
#endif
        fill(black,0,26,480,246);
        label(message,240,139,16,1);
    } else {
        label("^",18,37,15,1);
        label("N",18,52,13,1);
        scale_bar(position);
    }
    label("OpenStreetMap",9,263,13,0);
    button(MAP_PAD_X,MAP_PLUS_Y,MAP_PAD_SIZE,MAP_PAD_SIZE,"+",on_map);
    button(MAP_PAD_X,MAP_MINUS_Y,MAP_PAD_SIZE,MAP_PAD_SIZE,"-",on_map);
    button(MAP_PAD_X,MAP_UP_Y,MAP_PAD_SIZE,MAP_PAD_SIZE,"^",on_map);
    button(371,163,31,31,"<",on_map);
    button(MAP_PAD_X,MAP_CENTER_Y,MAP_PAD_SIZE,MAP_PAD_SIZE,"O",on_map);
    button(441,163,31,31,">",on_map);
    button(MAP_PAD_X,MAP_DOWN_Y,MAP_PAD_SIZE,MAP_PAD_SIZE,"v",on_map);
    button(414,246,61,24,"BACK",on_map);
}

#ifdef MAP_RF_ICON
static unsigned copy_full(unsigned bank);
enum { PREVIEW_STEP=2, PREVIEW_W=480/PREVIEW_STEP, PREVIEW_H=272/PREVIEW_STEP,
       VG_MATRIX_MODE=0x1100, VG_QUALITY=0x1102, VG_IMAGE_MODE=0x1105,
       VG_IMAGE_MATRIX=0x1401, VG_IMAGE_NORMAL=0x1f00, VG_QUALITY_NEAREST=1, VG_QUALITY_FILTERED=4 };
static unsigned preview_texture, preview_valid, preview_pending, preview_generation;
static struct map_position preview_source, preview_target;

static unsigned same_position(const struct map_position *a,const struct map_position *b)
{
    return a->x==b->x && a->y==b->y && a->zoom==b->zoom;
}

static void discard_preview(void)
{
    if (preview_texture) {
        vg_finish();
        vg_destroy(preview_texture);
    }
    preview_texture=preview_valid=preview_pending=0;
}

static uint16_t average565(uint16_t a,uint16_t b)
{
    return ((a&0xf7de)>>1)+((b&0xf7de)>>1)+(a&b&0x0821);
}

static void capture_preview(const struct map_position *position)
{
    preview_generation=map_generation;
    preview_valid=preview_pending=0;
    vg_get_error();
    if (!preview_texture) preview_texture=vg_create(3,PREVIEW_W,PREVIEW_H,VG_QUALITY_NEAREST|VG_QUALITY_FILTERED);
    if (!preview_texture || vg_get_error()) return;
    vg_finish();
    uint16_t *staging=map_preview_scratch();
    /* Capture before adding overlays so the title and touch controls stay fixed while panning. */
    for (unsigned top=0;top<PREVIEW_H;) {
        unsigned rows=PREVIEW_H-top;
        if (rows>MAP_WIDTH*MAP_ROWS/PREVIEW_W) rows=MAP_WIDTH*MAP_ROWS/PREVIEW_W;
        for (unsigned row=0;row<rows;++row) {
            const volatile uint16_t *line=draw_canvas+(top+row)*PREVIEW_STEP*480;
            map_sync_canvas_span(line,480);
            map_sync_canvas_span(line+480,480);
            for (unsigned x=0;x<PREVIEW_W;++x) {
                unsigned src=x*PREVIEW_STEP;
                staging[row*PREVIEW_W+x]=average565(average565(line[src],line[src+1]),
                    average565(line[src+480],line[src+481]));
            }
        }
        uintptr_t end=(uintptr_t)(staging+PREVIEW_W*rows);
        for (uintptr_t line=(uintptr_t)staging&~(uintptr_t)31;line<end;line+=32)
            __asm__ volatile("mcr p15,0,%0,c7,c10,1" :: "r"(line) : "memory");
        __asm__ volatile("dsb sy" ::: "memory");
        vg_upload(preview_texture,staging,PREVIEW_W*2,3,0,top,PREVIEW_W,rows);
        vg_finish();
        if (vg_get_error()) return;
        top+=rows;
    }
    preview_source=*position;
    preview_target=*position;
    preview_valid=1;
}

static void draw_preview(const struct map_position *next)
{
    int shift=18-next->zoom, zoom=(int)next->zoom-(int)preview_source.zoom;
    float scale=zoom>=0 ? (float)(1u<<zoom) : 1.f/(1u<<-zoom);
    int dx=(int)(preview_source.x>>shift)-(int)(next->x>>shift);
    int dy=(int)(preview_source.y>>shift)-(int)(next->y>>shift);
    const float matrix[9]={PREVIEW_STEP*scale,0,0,0,-PREVIEW_STEP*scale,0,
                           240.f+dx-240.f*scale,136.f-dy+136.f*scale,1};
    float old[9];
    int mode=vg_get_i(VG_MATRIX_MODE),quality=vg_get_i(VG_QUALITY),image=vg_get_i(VG_IMAGE_MODE);
    vg_set_i(VG_MATRIX_MODE,VG_IMAGE_MATRIX);
    vg_get_matrix(old);
    vg_set_i(VG_IMAGE_MODE,VG_IMAGE_NORMAL);
    vg_set_i(VG_QUALITY,VG_QUALITY_FILTERED);
    fill(black,0,0,480,272);
    vg_load_matrix(matrix);
    vg_draw(preview_texture);
    vg_load_matrix(old);
    vg_set_i(VG_MATRIX_MODE,mode);
    vg_set_i(VG_QUALITY,quality);
    vg_set_i(VG_IMAGE_MODE,image);
    vg_finish();
    full_controls(MAP_PANEL_DRAWN,next);
    preview_target=*next;
    preview_pending=3;
}
#endif

static unsigned copy_full(unsigned bank)
{
    vg_finish();
    if (!map_on_screen(map_display(),bank)) return 0;
    int scissor=vg_get_i(VG_SCISSORING);
    vg_set_i(VG_SCISSORING,0);
    const uint16_t *target=*map_target_address(18);
    for (unsigned bottom=68;bottom<=272;bottom+=68)
        map_native_pixels(target+(bottom-1)*480,-960,3,0,272-bottom,480,68);
    vg_finish();
    vg_set_i(VG_SCISSORING,scissor);
    painted_outputs |= 1u<<bank;
    return 1;
}

unsigned map_draw_native(unsigned exclusive)
{
    unsigned view=map_panel_visible(), bank=*(volatile uint8_t *)0x20380cbc&1u;
    unsigned full=view==MAP_VIEW_FULL;
    if (full!=exclusive) {
        /* Stock state may have advanced while the map owned this LCD bank. */
        if (exclusive && (painted_outputs & (1u<<bank)))
            *(volatile uint8_t *)0x20380c98 |= 1;
        return 0;
    }
    if (!view && !map_live_busy() && !painted_outputs) return 0;
    if (!map_panel_begin_draw()) { if (full) map_host_changed(); return full; }
    /* Layers 7/11/13/15 belong to the native picker and scope. Restore the
       caller's actual EGL surface and context, including cleanup-only frames. */
    unsigned display=map_egl_display(), context=map_egl_context();
    unsigned draw=map_egl_surface(0x3059), read=map_egl_surface(0x305a);
    int scissor=vg_get_i(VG_SCISSORING);
    float saved[4];
    map_color_get(0x1121,4,saved);
#ifdef MAP_RF_ICON
    if (!full && preview_texture && map_off_screen(map_offscreen(),18)) discard_preview();
#endif
    if (full ? !map_off_screen(map_offscreen(),18) : !map_on_screen(map_display(),bank)) {
        map_egl_current(display,draw,read,context);
        map_panel_end_draw();
        return full;
    }
    int output_scissor=vg_get_i(VG_SCISSORING);
    float output_color[4];
    map_color_get(0x1121,4,output_color);
    vg_set_i(VG_SCISSORING,0);
    unsigned first=full && !full_active;
    full_active=full;
    if (first) {
        painted_outputs=0;
        published_result=MAP_PANEL_HIDDEN;pending_outputs=0;
    }
    struct map_position current,next;
    if (full) {
        map_next_position(&current,0,0,0);
        map_panel_position(&next);
        draw_canvas=*map_target_address(18);
#ifdef MAP_RF_ICON
        unsigned bit=1u<<bank;
        if (preview_valid && (map_status==MAP_LOADING || map_status==MAP_COMPLETE) &&
            !same_position(&next,&preview_target)) {
            /* A new input supersedes the partially assembled view on this same canvas. */
            if (map_status==MAP_COMPLETE || (map_work_row && canvas_generation==map_generation)) map_pan(0,0);
            draw_preview(&next);
        }
        if (preview_pending && (map_status==MAP_LOADING || map_status==MAP_COMPLETE)) {
            if ((preview_pending&bit) && copy_full(bank)) preview_pending&=~bit;
            if (preview_pending) map_host_changed();
            goto finish;
        }
        preview_pending=0;
#endif
    }
    if (full && (first || canvas_generation!=map_generation)) {
        canvas_generation=map_generation;
        fill(black,0,0,480,272);
    }
    unsigned result=map_panel_render_owned();
    if (full) {
        unsigned output=1u<<bank;
#ifdef MAP_RF_ICON
        if (result==MAP_PANEL_DRAWN) {
            if (preview_valid && !same_position(&current,&next)) {
                /* The preview already reflects input queued for the next read. */
                map_host_changed();
                goto finish;
            }
            if (published_result!=MAP_PANEL_DRAWN || preview_generation!=map_generation) capture_preview(&current);
        }
#endif
        if (result==MAP_PANEL_LOADING) {
            /* Keep both LCD banks on their last complete picture while the card worker pans. */
            if (!(painted_outputs&output) && map_on_screen(map_display(),bank)) {
                /* Stock text selects the offscreen layer itself. Keep it out of the base map. */
                int screen_scissor=vg_get_i(VG_SCISSORING);
                float screen_color[4];
                map_color_get(0x1121,4,screen_color);
                vg_set_i(VG_SCISSORING,0);
                fill(black,0,0,480,272);
                vg_finish();
                vg_set_i(VG_SCISSORING,screen_scissor);
                map_color_set(0x1121,4,screen_color);
                painted_outputs|=output;
            }
        } else {
            if (published_result!=result || published_generation!=map_generation) {
                full_controls(result,&current);
                published_generation=map_generation;published_result=result;pending_outputs=3;
            }
            if ((pending_outputs&output) && copy_full(bank)) pending_outputs &= ~output;
            if (pending_outputs) map_host_changed();
        }
    } else if (view == MAP_VIEW_POPUP && (result == MAP_PANEL_DRAWN || result == MAP_PANEL_LOADING)) {
        popup_map_border(result == MAP_PANEL_DRAWN);
        if (result == MAP_PANEL_DRAWN) {
#if defined(MAP_RF_ICON) && defined(APRS_POPUP_NAME_BELOW)
            popup_caption();
#endif
        }
    }
    if (view==MAP_VIEW_POPUP)
        popup_arrow(result!=MAP_PANEL_DRAWN && result!=MAP_PANEL_LOADING);
    if (!full && painted_outputs) {
        painted_outputs &= ~(1u<<bank);
        if (painted_outputs) {
            *(volatile uint8_t *)0x20380c98 |= 1;
            *(volatile uint8_t *)0x203806f7 |= 0x40;
        }
    }
#ifdef MAP_RF_ICON
finish:
#endif
    vg_finish();
    if (!full && map_on_screen(map_display(),bank)) {
        vg_set_i(VG_SCISSORING,output_scissor);
        map_color_set(0x1121,4,output_color);
    }
    map_egl_current(display,draw,read,context);
    vg_set_i(VG_SCISSORING,scissor);
    map_color_set(0x1121,4,saved);
    map_panel_end_draw();
    return full;
}
