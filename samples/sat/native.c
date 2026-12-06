/* Native BI1BIF adapter. No ICAP loader, SQ6 runtime or SD executable required.
 * Addresses are admitted only by the builder's exact regional v1.8.1 hash.
 * The small Api structure is an internal interface to the vendored tracker.
 */
#include "core/icap.h"
#include "core/tuner.h"
#include "core/satellite_display.h"
#include "native_layout.h"
#include <stdint.h>
#include <string.h>
#include <stdatomic.h>

#define U8(a) (*(volatile uint8_t *)(a))
#define U32(a) (*(volatile uint32_t *)(a))
#ifdef SAT_REGION_J
#define ROM(a) ((uintptr_t)(a))
#define RTX(a) ((uintptr_t)(a))
#else
#define ROM(a) ((uintptr_t)(a)+228u)
#define RTX(a) ((uintptr_t)(a)+224u)
#endif
typedef struct { uint32_t w[18]; } Row;
static Row *const menus=(Row *)NATIVE_MENU;
static struct {
    _Atomic unsigned visible, running, stopping;
    unsigned held, dirty, last_draw, finished, saved_data;
    char lines[8][32], status[32];
    uint8_t initial_data[4096];
} ui;
static unsigned painted_outputs;
extern uint8_t __core_data[], __core_data_end[], __core_bss[], __core_bss_end[];
extern int app_main(Api *);
static unsigned lock(void) { unsigned c;__asm__ volatile("mrs %0,cpsr\n cpsid i":"=r"(c)::"memory");return c; }
static void unlock(unsigned c) { __asm__ volatile("dmb sy\n msr cpsr_c,%0"::"r"(c):"memory"); }
static uint32_t ticks(void) { return U32(0x20381e08); }
static void refresh(void) { unsigned c=lock();U8(0x203806f7)|=0x40;unlock(c); }
static void text_copy(char *d,const char *s,unsigned cap) { unsigned n=0;while(n+1<cap&&s[n]){d[n]=s[n];n++;}d[n]=0; }
static void line(unsigned n,const char *s) { if(n>=8)return;unsigned c=lock();text_copy(ui.lines[n],s,32);ui.dirty=1;unlock(c); }
static void clear(void) { unsigned c=lock();memset(ui.lines,0,sizeof(ui.lines));ui.dirty=1;unlock(c); }
static void print(const char *s) { line(7,s); }
static void sleep_ms(unsigned ms) { ((unsigned (*)(unsigned,unsigned))RTX(0x202d488c))(0,ms?ms:1); }
static int conflicting_mode(void) {
    /* BI1BIF keeps APRS's binding separately from the factory GPS selector.
     * A paused/off-channel APRS binding may still arm automatic beacons. */
    return U32(NATIVE_APRS_BOUND)!=0 || U8(NATIVE_FT_STATE)!=0;
}
static int stopping(void) { if(conflicting_mode())atomic_store(&ui.stopping,1);return atomic_load(&ui.stopping); }
int bi_selected(void) { unsigned n=U8(0x203806f9);return n<=1?(int)n:-1; }
int bi_radio_state(void *out) {
    RadioState *s=out;int n=bi_selected();if(!s||n<0)return -1;
    memset(s,0,sizeof(*s));s->main=U32(0x20380714);
    s->mode=U8(0x203ebc2eu + 5+36*(unsigned)n);s->tx=U8(0x203806f4)>>7;
    return 0;
}
int bi_clock(RadioClock *out) {
    RadioClock *c=out;char date[8]={0},time[8]={0};unsigned v[6];
    /* GPS UTC, never an assumed local RTC offset. */
    if(!((unsigned (*)(void))ROM(0x2021300c))())return -1;
    ((void (*)(char *))ROM(0x20212b64))(time);
    ((void (*)(char *))ROM(0x20212b80))(date);
    for(unsigned i=0;i<6;i++) { const char *p=(i<3?date:time)+2*(i%3);
        if((unsigned)(p[0]-'0')>9||(unsigned)(p[1]-'0')>9)return -1;
        v[i]=(p[0]-'0')*10+p[1]-'0'; }
    static const uint8_t days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    unsigned y=2000+v[2],m=v[1],d=v[0];
    if(y<2025||m<1||m>12||!d||d>days[m-1]+(m==2&&y%4==0)||v[3]>23||v[4]>59||v[5]>59)return -1;
    *c=(RadioClock){y,m,d,v[3],v[4],v[5],0};return 0;
}
/* Fixed folder and allowlisted names; the original tracker validates contents. */
static int file_open(const char *name,unsigned write) {
    static const char *const allowed[]={"SAT.CFG","SAT.TLE","SAT.BAK","SATN0.TLE","SATN1.TLE","SATDBG.LOG"};
    unsigned i;for(i=0;i<sizeof(allowed)/sizeof(*allowed);i++)if(!strcmp(name,allowed[i]))break;
    if(i==sizeof(allowed)/sizeof(*allowed)||write>1)return -1;
    char path[64]="C:\\IC-705\\SAT\\";text_copy(path+14,name,sizeof(path)-14);
    int fd=-1;unsigned mode=write?0x202:0;
    return ((int (*)(const char*,unsigned,int*))ROM(0x2023fec8))(path,mode,&fd)?-1:fd;
}
static int file_read(int fd,void *buf,int cap) { unsigned n=0;if(cap<0)return -1;return ((int (*)(int,void*,unsigned,unsigned*))ROM(0x2023ff00))(fd,buf,(unsigned)cap,&n)?-1:(int)n; }
static int file_write(int fd,const void *buf,int cap) { unsigned n=0;if(cap<0)return -1;return ((int (*)(int,const void*,unsigned,unsigned*))ROM(0x2023ff18))(fd,buf,(unsigned)cap,&n)?-1:(int)n; }
static int file_close(int fd) { return ((int (*)(int))ROM(0x2023fee4))(fd)?-1:0; }
static Api api={.abi=3,.radio=0x705,
#ifdef SAT_REGION_J
    .build=0x0705140a,
#else
    .build=0x07051405,
#endif
    .size=sizeof(Api),.print=print,.line=line,.clear=clear,.open=file_open,
    .read=file_read,.write=file_write,.close=file_close,.sleep=sleep_ms,
    .ticks=ticks,.radio_state=bi_radio_state,.stop=stopping,.clock=bi_clock};

void satellite_display_begin(Api *a) { (void)a; }
void satellite_display_pages(const char *a,const char *b) { (void)b;satellite_display_text(a); }
void satellite_display_text(const char *s) { unsigned c=lock();text_copy(ui.status,s,sizeof(ui.status));ui.dirty=1;unlock(c); }
void satellite_display_poll(void) {}
void satellite_display_end(void) {}
const char *satellite_display_debug(unsigned row) { (void)row;return "BI1BIF native"; }

static void worker(void) {
    unsigned size=(unsigned)(__core_data_end-__core_data);
    if(!ui.saved_data){memcpy(ui.initial_data,__core_data,size);ui.saved_data=1;}
    else memcpy(__core_data,ui.initial_data,size);
    memset(__core_bss,0,(unsigned)(__core_bss_end-__core_bss));
    int rc=app_main(&api);
    satellite_display_text(rc==SAT_APP_RESTORE_FAILED?"RESTORE INCOMPLETE":rc?"SAT stopped / check SD & GPS":"SAT stopped");
    atomic_store(&ui.running,0);ui.finished=1;refresh();
}
static void start(void) {
    ((void (*)(void))ROM(0x200cd828))();
    ((void (*)(void))ROM(0x200f192c))();
    if(atomic_load(&ui.running))return;
    clear();atomic_store(&ui.stopping,0);ui.finished=0;atomic_store(&ui.visible,1);
    if(conflicting_mode()){line(0,"SAT / mode busy");line(2,"Turn APRS and FT8/4 OFF");ui.finished=1;refresh();return;}
    static const uintptr_t task[]={(uintptr_t)worker,0xe8,1,16384};
    atomic_store(&ui.running,1);
    unsigned id=((unsigned (*)(const uintptr_t*,unsigned))RTX(0x202d48c1))(task,0);
    if(!id){atomic_store(&ui.running,0);ui.finished=1;line(2,"Cannot allocate SAT task");}
    refresh();
}
unsigned sat_action(unsigned *tone) { *tone=1;((void (*)(void (*)(void)))ROM(0x200cd7dc))(start);return 1; }
static Row quick_saved,row_saved;
static uint16_t ids[96];
static unsigned quick_count,leased;
static unsigned quick_hide(unsigned index) { return index==quick_count?0:((unsigned (*)(unsigned))quick_saved.w[5])(index); }
void sat_quick(unsigned id,unsigned parent) {
    if(leased){
        /* A second QUICK opening must never wrap our own visibility callback. */
        if(menus[1].w[5]==(uintptr_t)quick_hide)menus[1]=quick_saved;
        menus[169]=row_saved;leased=0;
    }
    ((void (*)(unsigned,unsigned))PREVIOUS_QUICK)(id,parent);
    if(id!=1)return;
    quick_saved=menus[1];quick_count=((uint8_t *)&quick_saved)[1]+1;
    if(quick_count>=96)return;
    memcpy(ids,(const void *)quick_saved.w[17],quick_count*sizeof(*ids));ids[quick_count]=169;
    row_saved=menus[169];leased=1;menus[169]=menus[93];
    menus[169].w[2]=(uintptr_t)sat_action;
    menus[169].w[13]=menus[169].w[15]=(uintptr_t)"SAT Tracker";
    menus[1].w[5]=(uintptr_t)quick_hide;menus[1].w[17]=(uintptr_t)ids;
    ((uint8_t *)&menus[1])[1]=quick_count;
    refresh();
}
static void stop(void) {
    if(atomic_load(&ui.running)){atomic_store(&ui.stopping,1);satellite_display_text("Stopping / restoring radio");}
    else {atomic_store(&ui.visible,0);U8(0x20380c98)|=1;}
    refresh();
}
void sat_input(void) {
    if(!atomic_load(&ui.visible))return;
    if(U8(0x204bab5d)!=1 || U8(0x20380431)==9 || conflicting_mode())stop();
    unsigned now=ticks();if(ui.dirty||now-ui.last_draw>=500){ui.last_draw=now;refresh();}
}
unsigned sat_touch(void) {
    if(!atomic_load(&ui.visible))return 0;
    unsigned x=256u*U8(0x203e1f24)+U8(0x203e1f25),y=256u*U8(0x203e1f26)+U8(0x203e1f27);
    if(U8(0x203e1f23)||x==9999||!(x|y)){unsigned h=ui.held;ui.held=0;return h;}
    if(ui.held)return 1;
    if(U8(0x20380721)||U8(0x2038072a)){ui.held=1;return 1;}
    /* Native menus and volume/MULTI overlays keep ownership of their touches. */
    unsigned page=U8(0x203e84c9);
    if(y<86||(page&&page!=9)||U8(0x203e84ca)||U8(0x203807dd)||
       U8(0x204bd028)||U8(0x204bd0f4))return 0;
    ui.held=1;if(y>=242)stop();return 1;
}
struct Paint {unsigned offscreen,display;float color[4];};
static void draw_text(const char *s,unsigned x,unsigned y,unsigned size) {
    const uint16_t p[]={x,y+10};
    ((void (*)(unsigned,unsigned,const char*,unsigned,unsigned,unsigned,unsigned,const uint16_t*,unsigned,unsigned))ROM(0x20142698))(18,0,s,strlen(s),1,size,15,p,0,0);
}
void sat_prepare(void) {
    if(!atomic_load(&ui.visible)&&painted_outputs){
        unsigned slot=U8(0x20380cbc)&1;
        U8(0x20380c98)|=1;painted_outputs&=~(1u<<slot);
        if(painted_outputs)refresh();
    }
}
void sat_frame(void) {
    unsigned page=U8(0x203e84c9);
    if(!atomic_load(&ui.visible)||U8(0x204bab5d)!=1||(page&&page!=9)||U8(0x203e84ca)||U8(0x203807dd)||U8(0x20380721)||U8(0x2038072a))return;
    /* Paint only the native lower panel; modal/AF/MULTI layers are never covered. */
    if(U8(0x204bd028)||U8(0x204bd0bc)||U8(0x204bd0f4))return;
    painted_outputs|=1u<<(U8(0x20380cbc)&1);
    struct Paint p;
    p.offscreen=((unsigned (*)(void))ROM(0x20195188))();p.display=((unsigned (*)(void))ROM(0x20194c10))();
    if(!((unsigned (*)(unsigned,unsigned))ROM(0x201951ac))(p.offscreen,18))return;
    ((void (*)(unsigned,unsigned,float*))ROM(0x202632a1))(0x1121,4,p.color);
    static const float bg[]={.035f,.055f,.065f,1};
    ((void (*)(unsigned,unsigned,const float*))ROM(0x202631f3))(0x1121,4,bg);
    ((void (*)(int,int,int,int))ROM(0x2026362f))(0,0,480,186);
    char rows[8][32],status[32];unsigned c=lock();memcpy(rows,ui.lines,sizeof(rows));memcpy(status,ui.status,sizeof(status));ui.dirty=0;unlock(c);
    for(unsigned n=0;n<8;n++)draw_text(rows[n],8,90+17*n,13);
    draw_text(status,8,227,12);draw_text(ui.finished?"CLOSE / EXIT":"STOP AND RESTORE / EXIT",8,251,13);
    ((void (*)(unsigned,unsigned,const float*))ROM(0x202631f3))(0x1121,4,p.color);
    ((void (*)(void))ROM(0x20263191))();
    if(((unsigned (*)(unsigned,unsigned))ROM(0x20194c18))(p.display,U8(0x20380cbc))) {
        const uint16_t *src=*(const uint16_t **)((unsigned (*)(unsigned))ROM(0x20195190))(18);
        ((void (*)(const uint16_t*,int,unsigned,int,int,int,int))ROM(0x20263b13))(src+271*480,-960,3,0,0,480,186);
        ((void (*)(void))ROM(0x20263191))();
    }
    ((unsigned (*)(unsigned,unsigned))ROM(0x201951ac))(p.offscreen,18);
}
