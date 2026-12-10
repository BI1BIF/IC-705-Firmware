/* IC-705 integrated image adapter. The launcher calls start after selecting AM.
   The same resource byte is checked by the installed APRS and D-VOICE code. */
#include "acars-panel.h"
#include "acars-airband.h"

#ifdef ACARS_EMBEDDED
#include "acars-imports.h"
#else
extern volatile uint8_t dmr_owns_fm;
extern volatile uint32_t acars_ft_state, acars_ft_stage, acars_sstv_tx;
extern volatile uint32_t * volatile acars_cw_state;
extern unsigned acars_sstv_rx(void);
extern unsigned aprs_overlay_unload(void);
extern void aprs_slot_quick(unsigned,unsigned);
extern uint32_t acars_native_menu[];
extern void *radio_alloc(unsigned);
extern void radio_free(void *);
#endif

enum { ACARS_RADIO_OWNER=2 };
#define BYTE(address) (*(volatile uint8_t *)(address))
#define WORD(address) (*(volatile uint32_t *)(address))
#ifndef ACARS_GRAPHICS_SHIFT
#define ACARS_GRAPHICS_SHIFT 0
#endif
enum { SCOPE_FULL=9, HOLD_BIT=0x40, LIST_SCOPE=1, BORROW_MINI=2, BORROW_EXPANDED=4, BORROW_HOLD=8 };
#define SCOPE_PAGE BYTE(0x203e84c9)
#define SCOPE_EXPANDED BYTE(0x203e84cf)
#define SCOPE_FLAGS BYTE(0x203807ae)
static unsigned list_scope;

enum { QUICK=1, FIRST_ITEM=170, NATIVE_ROWS=18, QUICK_MAX=32, FUNCTION_TILE=793 };
typedef struct { uint32_t w[NATIVE_ROWS]; } Picker;
static Picker saved_quick[3];
static uint16_t quick_rows[QUICK_MAX+2];
static unsigned quick_borrowed, quick_extra, quick_pending, touch_held;

void acars_705_quick_restore(void)
{
    if (!quick_borrowed) return;
    Picker *menu=(Picker *)acars_native_menu;
    menu[QUICK]=saved_quick[0];
    menu[FIRST_ITEM]=saved_quick[1];
    menu[FIRST_ITEM+1]=saved_quick[2];
    quick_borrowed=0;
}

static void leave_quick(void)
{
    ((void (*)(void))(0x200cd828+ACARS_GRAPHICS_SHIFT))();
    acars_705_quick_restore();
}

static void show_list(void) { leave_quick(); acars_open_list(); quick_pending=0; }
static void redraw(void) { BYTE(0x203806f7)|=0x40; }
static void stop_rx(void) { leave_quick(); acars_stop(); redraw(); quick_pending=0; }
static void start_rx(void) { leave_quick(); if (acars_airband_am()) acars_start(); redraw(); quick_pending=0; }

static unsigned function_visible(void)
{
    return BYTE(0x204bab5d)==3 && BYTE(0x203e8500)==1 && !*(volatile uint16_t *)0x203e1a28;
}

unsigned acars_705_function_action(unsigned action)
{
    if (action!=39 || BYTE(0x20380431)!=24 || !function_visible() || !acars_airband_am() ||
        *(volatile uint16_t *)0x204021b8!=0x1c0) return 0;
    if (acars_active()) acars_stop();
    else if (!acars_start()) return 0;
    redraw();
    return 1;
}

static void function_bezel(unsigned art)
{
    ((void (*)(unsigned,unsigned,unsigned))(0x201430e4+ACARS_GRAPHICS_SHIFT))(18,FUNCTION_TILE,12);
    ((void (*)(unsigned,unsigned,unsigned,unsigned,unsigned))(0x2014429c+ACARS_GRAPHICS_SHIFT))
        (18,FUNCTION_TILE,art+1,art,art+2);
}

void acars_705_function_draw(const uint8_t *frame,unsigned full)
{
    static unsigned drawn;
    if (frame[53]!=2 || !acars_airband_am()) {
        /* In FM the original FUNCTION handler owns the APRS tile. */
        if (!full && frame[53]==2 && drawn && (BYTE(0x203e2128)>>4)!=7)
            function_bezel(432);
        drawn=0;
        return;
    }
    unsigned active=acars_active(),focused=frame[54]==4;
    /* Native incremental frames can repaint the borrowed tile. */
    drawn=1;
    function_bezel(active ? 435 : 432);
    typedef void (*Text)(unsigned,unsigned,const char *,unsigned,unsigned,unsigned,unsigned,const uint16_t *,unsigned,unsigned);
    Text draw=(Text)(0x20142698+ACARS_GRAPHICS_SHIFT);
    const uint16_t title[]={45,33},value[]={45,68};
    draw(18,FUNCTION_TILE,"ACARS",5,1,17,15,title,1,0);
    draw(18,FUNCTION_TILE,active?"ON":"OFF",active?2:3,1,14,active?57:27,value,1,0);
    if (focused) ((void (*)(unsigned,unsigned,unsigned))(0x20144528+ACARS_GRAPHICS_SHIFT))(18,FUNCTION_TILE,243);
}

static unsigned defer_item(unsigned *tone,void (*operation)(void))
{
    *tone=1;
    quick_pending=1;
    ((void (*)(void (*)(void)))(0x200cd7dc+ACARS_GRAPHICS_SHIFT))(operation);
    return 1;
}

static unsigned list_item(unsigned *tone) { return defer_item(tone,show_list); }
static unsigned stop_item(unsigned *tone) { return defer_item(tone,stop_rx); }
static unsigned start_item(unsigned *tone) { return defer_item(tone,start_rx); }

static unsigned quick_hide(unsigned index)
{
    if (index<quick_extra) return 0;
    return ((unsigned (*)(unsigned))saved_quick[0].w[5])(index-quick_extra);
}

void acars_705_quick(unsigned id,unsigned parent)
{
    acars_705_quick_restore();
    const unsigned active=acars_active();
    if (id==QUICK && acars_airband_am()) {
        Picker *menu=(Picker *)acars_native_menu;
        Picker *quick=menu+QUICK;
        uint8_t *attributes=(uint8_t *)quick;
        unsigned stock_count=attributes[1]+1;
        if (stock_count<=QUICK_MAX && quick->w[17] && quick->w[5]) {
            saved_quick[0]=*quick;
            saved_quick[1]=menu[FIRST_ITEM];
            saved_quick[2]=menu[FIRST_ITEM+1];
            const char *const titles[]={active?"ACARS RX List":"Start ACARS","Stop ACARS"};
            unsigned (*const actions[])(unsigned *)={active?list_item:start_item,stop_item};
            quick_extra=active?2:1;
            for (unsigned i=0;i<quick_extra;++i) {
                unsigned n=FIRST_ITEM+i;
                quick_rows[i]=n;
                menu[n]=menu[93];
                menu[n].w[2]=(uintptr_t)actions[i];
                menu[n].w[13]=menu[n].w[15]=(uintptr_t)titles[i];
            }
            const uint16_t *old=(const uint16_t *)quick->w[17];
            for (unsigned i=0;i<stock_count;++i) quick_rows[i+quick_extra]=old[i];
            quick->w[5]=(uintptr_t)quick_hide;
            quick->w[9]=0;
            quick->w[17]=(uintptr_t)quick_rows;
            attributes[1]+=quick_extra;
            quick_borrowed=1;
        }
    }
    aprs_slot_quick(id,parent);
}

static unsigned lock(void)
{
    unsigned flags;
    __asm__ volatile("mrs %0,cpsr\ncpsid i" : "=r"(flags) :: "memory");
    return flags;
}

static void unlock(unsigned flags)
{
    __asm__ volatile("msr cpsr_c,%0" : : "r"(flags) : "memory");
}

static unsigned tx_busy(void)
{
    return (BYTE(0x203806f4)&0xa0) || (BYTE(0x203809a1)&16) || WORD(0x203809ac) || WORD(0x203809b0);
}

unsigned acars_claim_radio(void)
{
    if (acars_sstv_rx()) return 0;
    unsigned flags=lock();
    if (dmr_owns_fm || acars_ft_state || acars_ft_stage || acars_sstv_tx ||
        (acars_cw_state && *acars_cw_state) || tx_busy()) {
        unlock(flags);
        return 0;
    }
    dmr_owns_fm=ACARS_RADIO_OWNER;
    unlock(flags);
    if (!aprs_overlay_unload() || tx_busy()) {
        acars_release_radio();
        return 0;
    }
    return 1;
}

void acars_release_radio(void)
{
    unsigned flags=lock();
    if (dmr_owns_fm==ACARS_RADIO_OWNER) dmr_owns_fm=0;
    unlock(flags);
}

void *acars_alloc(unsigned bytes) { return radio_alloc(bytes); }
void acars_free(void *memory) { radio_free(memory); }

void acars_list_chrome(unsigned open)
{
    unsigned (*have_scope)(void)=(void *)(0x200f1e48+ACARS_GRAPHICS_SHIFT);
    void (*set_scope)(unsigned)=(void *)(0x200f1f04+ACARS_GRAPHICS_SHIFT);
    void (*expand_scope)(unsigned)=(void *)(0x200f1b30+ACARS_GRAPHICS_SHIFT);
    if (open && !list_scope) {
        list_scope=LIST_SCOPE;
        if (SCOPE_PAGE==SCOPE_FULL) {
            if (!SCOPE_EXPANDED) { list_scope|=BORROW_EXPANDED; expand_scope(0); }
        } else if (!have_scope()) {
            list_scope|=BORROW_MINI;
            set_scope(1);
        }
        // HOLD is the stock spectrum freeze flag and does not select a layout.
        unsigned flags=lock();
        if (!(SCOPE_FLAGS&HOLD_BIT)) { list_scope|=BORROW_HOLD; SCOPE_FLAGS|=HOLD_BIT; }
        unlock(flags);
        redraw();
    } else if (!open && list_scope) {
        if (list_scope&BORROW_MINI) set_scope(0);
        if ((list_scope&BORROW_EXPANDED) && SCOPE_PAGE==SCOPE_FULL && SCOPE_EXPANDED)
            expand_scope(0);
        unsigned flags=lock();
        if (list_scope&BORROW_HOLD) SCOPE_FLAGS&=~HOLD_BIT;
        list_scope=0;
        unlock(flags);
        redraw();
    }
}

static unsigned degrees(const char *field,unsigned width,float *result)
{
    unsigned value=0, minutes=0;
    for (unsigned i=0;i<width+6;++i) {
        unsigned d=(unsigned)(field[i]-'0');
        if (d>9) return 0;
        if (i<width) value=value*10+d;
        else minutes=minutes*10+d;
    }
    unsigned limit=width==2?90:180;
    if (minutes>=600000 || value>limit || (value==limit && minutes)) return 0;
    *result=value+minutes/600000.f;
    char direction=field[width+6];
    if (direction==(width==2?'N':'E')) return 1;
    if (direction!=(width==2?'S':'W')) return 0;
    *result=-*result;
    return 1;
}

static unsigned local_time(void)
{
    /* The factory RTC cache holds local BCD time. */
    unsigned seconds=0;
    for (unsigned i=0;i<3;++i) {
        unsigned bcd=BYTE(0x2038079e + i), low=bcd&15;
        unsigned value=(bcd>>4)*10+low;
        if (low>9 || value>=(i?60u:24u)) return 86400;
        seconds=seconds*60+value;
    }
    return seconds;
}

void acars_705_navigation(void)
{
    const int gps_shift=ACARS_GRAPHICS_SHIFT ? -152 : 0;
    unsigned mode=BYTE(0x203eb16c);
    unsigned valid=mode==2 || (mode==1 && ((unsigned (*)(void))(0x20074650+gps_shift))());
    float lat=0,lon=0;
    if (valid) {
        char latitude[12],longitude[12];
        ((void (*)(char *,unsigned))(0x20073b70+gps_shift))(latitude,mode==2);
        ((void (*)(char *,unsigned))(0x20073b58+gps_shift))(longitude,mode==2);
        valid=degrees(latitude,2,&lat) && degrees(longitude,3,&lon);
    }
    acars_set_site(lat,lon,valid?mode:0);
    unsigned seconds=86400;
    if (((unsigned (*)(void))(0x2021300c+ACARS_GRAPHICS_SHIFT))()) {
        char utc[8];
        ((void (*)(char *))(0x20212b64+ACARS_GRAPHICS_SHIFT))(utc);
        unsigned t[3];
        for (unsigned i=0;i<3;++i) {
            unsigned hi=(unsigned)(utc[2*i]-'0'),lo=(unsigned)(utc[2*i+1]-'0');
            t[i]=hi<=9 && lo<=9 ? hi*10+lo : 100;
        }
        if (t[0]<24 && t[1]<60 && t[2]<60) seconds=t[0]*3600+t[1]*60+t[2];
    }
    unsigned local=local_time();
    int offset=*(volatile int16_t *)0x203eae88;
    if (seconds==86400 && local<86400 && offset>=-840 && offset<=840)
        seconds=((int)local-offset*60+86400)%86400;
    acars_set_clock(seconds,local);
}

/* The freestanding module has no C runtime or thread-local errno service. */
int *__wrap___errno(void)
{
    static int math_errno;
    return &math_errno;
}

/* Called at the existing audio task's after-decimation boundary. */
void acars_705_pcm(const int16_t *pcm, unsigned count)
{
    if (dmr_owns_fm==ACARS_RADIO_OWNER && acars_airband_am() && !tx_busy())
        acars_feed(pcm,count,WORD(0x20381e08));
}

static unsigned panel_home(void)
{
    unsigned page=SCOPE_PAGE;
    return BYTE(0x204bab5d)==1 && !*(volatile uint16_t *)0x203e1a28 &&
        !BYTE(0x203807dd) && !BYTE(0x203e84ca) && (!page || page==SCOPE_FULL) &&
        !BYTE(0x20380721) && !BYTE(0x2038072a);
}

static unsigned native_controls(void)
{
    unsigned af=BYTE(0x204bd19f);
    unsigned visible=BYTE(0x204bd028)?ACARS_MULTI:0;
    if (BYTE(0x204bd19e)) {
        if (af==2) visible|=ACARS_AF_MENU;
        else if (af==1 && !BYTE(0x204bd68d)) visible|=ACARS_AF_LEVEL;
    }
    if (BYTE(0x204bd0bc) && BYTE(0x204bd0bd)==1) visible|=ACARS_TWIN;
    return visible;
}

unsigned acars_705_display(unsigned repaint)
{
    const unsigned picker=*(volatile uint16_t *)0x203e1a28;
    if (picker!=QUICK) acars_705_quick_restore();
    if (acars_active() && !acars_airband_am()) { acars_stop(); redraw(); }
    unsigned home=panel_home();
    unsigned page=acars_draw(WORD(0x20381e08),home && !BYTE(0x204bd0f4),repaint,native_controls());
    if (home && acars_active()) {
        const volatile uint8_t *frame=(const volatile uint8_t *)0x204bab5c;
        if (!frame[48] && !frame[49]) acars_status(132);
        else if (!frame[51] && !frame[52] && !frame[53] && !frame[54]) acars_status(198);
        else if (!frame[55] && !frame[56]) acars_status(264);
        else if (!frame[41] && !frame[43]) acars_status(44);
    }
    return page;
}

static unsigned panel_available(void)
{
    return panel_home() && !BYTE(0x204bd0f4);
}

static void panel_feedback(void)
{
    const int shift=ACARS_GRAPHICS_SHIFT ? -152 : 0;
    redraw();
    ((void (*)(unsigned))(0x2007d478+shift))(1);
}

unsigned acars_705_touch_input(void)
{
    const volatile uint8_t *sample=(const uint8_t *)0x203e1f23;
    unsigned x=sample[1]*256u+sample[2],y=sample[3]*256u+sample[4];
    if (sample[0] || !(x|y) || x==9999) {
        unsigned old=touch_held;
        touch_held=0;
        return old==1;
    }
    if (!touch_held && acars_active()) {
        unsigned controls=native_controls();
        unsigned stock=(controls&ACARS_MULTI && x>=ACARS_MULTI_LEFT) ||
            (x<ACARS_AF_RIGHT && ((controls&ACARS_AF_MENU && y>=ACARS_AF_MENU_TOP) ||
                                 (controls&ACARS_AF_LEVEL && y>=ACARS_AF_LEVEL_TOP))) ||
            (controls&ACARS_TWIN && x>=ACARS_TWIN_LEFT && x<ACARS_TWIN_RIGHT &&
             y>=ACARS_TWIN_TOP && y<ACARS_TWIN_BOTTOM);
        touch_held=panel_available() && !stock && acars_touch(x,y)?1:2;
        if (touch_held==1) panel_feedback();
    }
    return touch_held==1;
}

unsigned acars_705_key_input(void)
{
    if (!panel_available() || native_controls() || BYTE(0x20380431)!=9 || !acars_exit()) return 0;
    panel_feedback();
    return 1;
}

#ifdef ACARS_EMBEDDED
extern unsigned acars_idle(void);
extern unsigned acars_wants_frame(void);

unsigned acars_705_poll(void)
{
    if (quick_borrowed && *(volatile uint16_t *)0x203e1a28!=QUICK && !quick_pending)
        acars_705_quick_restore();
    if (acars_active()) {
        static unsigned last_nav, last_draw;
        unsigned now=WORD(0x20381e08);
        if (!acars_airband_am()) { acars_stop(); redraw(); }
        if (!last_nav || now-last_nav>=1000) {
            last_nav=now;
            acars_705_navigation();
        }
        if (panel_available() && acars_wants_frame() && now-last_draw>=125) {
            last_draw=now;
            redraw();
        }
    }
    /* A deferred QUICK callback and a consumed press both have to retire. */
    return !quick_borrowed && !quick_pending && !touch_held &&
        !(acars_airband_am() && function_visible()) && acars_idle();
}
#endif
