/* Fixed-address FT business image and relocatable ACARS image, loaded by a card
   worker. The UI never waits for a filesystem call. */
#include <stdint.h>
#include "ft-acars-layout.h"

#define BYTE(a) (*(volatile uint8_t *)(a))
#define WORD(a) (*(volatile uint32_t *)(a))
#define HALF(a) (*(volatile uint16_t *)(a))
#define TICKS WORD(0x20381e08)
extern int sd_open(const char *,unsigned,int *),sd_read(int,void *,unsigned,unsigned *),sd_close(int);
extern void *radio_alloc(unsigned);
extern void radio_free(void *);
extern int radio_resource_matches(const uint8_t *,unsigned,const uint32_t *);
extern unsigned make_thread(const uintptr_t *,unsigned);
extern void stock_mode_close(void),stock_chooser_open(unsigned,unsigned),stock_chooser_close(void);
extern void stock_beep(unsigned),native_ft_exit(void),native_ft_start(void);
extern unsigned ft_touch_resume(void);
extern void stock_defer(void (*)(void));
extern volatile unsigned ft_session_state,ft_tx_stage;
extern volatile unsigned sstv_tx_state;
extern unsigned sstv_rx_only(void);
extern unsigned aprs_overlay_unload(void);

enum { NONE,FT,ACARS };
enum { OK,NO_CARD,MISSING,BAD_PACKAGE,NO_MEMORY,NO_WORKER,LOADING,REMOVED,BUSY,TIMEOUT };
static volatile unsigned epoch,job,working,done,cancelled;
static unsigned job_epoch,started,notice_at,ft_epoch,ft_loaded,ft_session,held,chooser;
static volatile unsigned notice;
static void *volatile completed;
unsigned sd_app_taken_epoch,sd_acars_start_pending;

unsigned sd_app_card_ready(void) { return BYTE(0x20380172)-3u<2; }
static unsigned lock(void) {
    unsigned flags;
    __asm__ volatile("mrs %0,cpsr\n cpsid i":"=r"(flags)::"memory");
    return flags;
}
static void unlock(unsigned f) { __asm__ volatile("dmb ish\n msr cpsr_c,%0"::"r"(f):"memory"); }
static void refresh(void) { BYTE(0x203806f7)|=0x40; }
static void tell(unsigned why) { notice=why;notice_at=TICKS;refresh(); }
static unsigned current(void) { return !cancelled && sd_app_card_ready() && epoch==job_epoch; }
static unsigned radio_available(void) { return !BYTE(AUDIO_OWNER) && !sstv_tx_state && !sstv_rx_only(); }
unsigned sd_app_ft_current(void) { return ft_session && sd_app_card_ready() && epoch==ft_epoch; }

/* Called at the native unmount store, including removal followed by reinsertion
   between two UI polls. No filesystem operation or memory release runs here. */
void sd_app_unmounted(volatile uint8_t *card,unsigned value) {
    unsigned f=lock();
    *card=value;++epoch;cancelled=1;
    if (ft_session) {
        if (ft_tx_stage==1) ft_tx_stage=0;
        else if (ft_tx_stage-2u<3) ft_tx_stage=5;
    }
    unlock(f);
}

static void worker(void) {
    static const uint32_t hashes[2][8]={FT_SHA,ACARS_SHA};
    static const char *const files[]={FT_PATH,ACARS_PATH};
    unsigned which=job-1,length=which?ACARS_FILE_BYTES:FT_FILE_BYTES;
    void *raw=0;int fd=-1;unsigned error=NO_CARD,offset=0,n=0;
    if (!current()) goto finish;
    if (sd_open(files[which],0,&fd)) { error=MISSING;goto finish; }
    error=NO_MEMORY;
    raw=radio_alloc((which?ACARS_ALLOCATION_BYTES:FT_FILE_BYTES)+31);
    if (!raw) goto close;
    uint8_t *bytes=(void *)(((uintptr_t)raw+31)&~31u);
    error=BAD_PACKAGE;
    while (offset<length && current()) {
        unsigned count=length-offset;if(count>1024) count=1024;
        if(sd_read(fd,bytes+offset,count,&n) || !n || n>count) goto close;
        offset+=n;
    }
    if (!current()) goto close;
    uint8_t extra;
    if (offset!=length || sd_read(fd,&extra,1,&n) || n) goto close;
    if (!current() || !radio_resource_matches(bytes,length,hashes[which])) goto close;
    error=OK;
close:
    if (sd_app_card_ready() && epoch==job_epoch && sd_close(fd) && !error) error=BAD_PACKAGE;
finish:;
    unsigned f=lock();
    if (!current()) error=!sd_app_card_ready()?NO_CARD:epoch!=job_epoch?REMOVED:notice==TIMEOUT?TIMEOUT:BUSY;
    if (!error) completed=raw;
    else if (raw) { unlock(f);radio_free(raw);f=lock(); }
    done=error+1;working=0;
    unlock(f);
}

unsigned sd_app_request(unsigned which) {
    if (!sd_app_card_ready()) { tell(NO_CARD);return 0; }
    if (working || done) return 0;
    if (which==FT && !radio_available()) { tell(BUSY);return 0; }
    job=which;job_epoch=epoch;cancelled=0;completed=0;started=TICKS;
    working=1;tell(LOADING);
    static const uintptr_t task[]={(uintptr_t)worker,0xe8,1,4096};
    if (!make_thread(task,0)) { working=0;job=0;tell(NO_WORKER);return 0; }
    return 1;
}

/* ACARS consumes its validated allocation on the UI poll, never from drawing.
   No second copy is needed: header, code and relocations share this allocation. */
void *sd_app_acars_take(void) {
    if(job!=ACARS || !done) return 0;
    void *raw=completed;
    unsigned result=done-1;done=0;job=0;completed=0;
    if(!current() && !result) result=REMOVED;
    if(result) { if(raw)radio_free(raw);sd_acars_start_pending=0;tell(result);return 0; }
    sd_app_taken_epoch=job_epoch;
    tell(OK);return raw;
}
unsigned sd_app_epoch(void) { return epoch; }

static unsigned mode_page(void) {
    return BYTE(0x204bab5d)==1 && BYTE(0x203e84c9)==2 && !BYTE(0x203e84ca) &&
        !BYTE(0x203807dd) && !BYTE(0x20380721) && !BYTE(0x2038072a) &&
        !BYTE(0x204bd028) && !BYTE(0x204bd0f4) && !BYTE(0x204bd0bc) &&
        !(BYTE(0x204bd19e) && BYTE(0x204bd19f)==2);
}
static unsigned home_available(void) {
    unsigned page=BYTE(0x203e84c9);
    return BYTE(0x204bab5d)==1 && (!page || page==9) && !BYTE(0x203e84ca) && !BYTE(0x203807dd);
}
unsigned sd_app_ft_touch(void) {
    unsigned x=256u*BYTE(0x203e1f24)+BYTE(0x203e1f25);
    unsigned y=256u*BYTE(0x203e1f26)+BYTE(0x203e1f27);
    if(BYTE(0x203e1f23) || x==9999 || !(x|y)) {
        if(!held)return ft_touch_resume();
        held=0;return 1;
    }
    if(held)return 1;
    if(!ft_session_state && mode_page() && x-393u<77 && y-171u<43) {
        held=1;stock_beep(1);
        stock_mode_close();
        sd_app_request(FT);
        return 1;
    }
    return ft_touch_resume();
}
unsigned sd_app_ft_select(void) {
    if (!sd_app_ft_current()) { tell(NO_CARD);return 0; }
    extern void sd_app_ft_start(void);
    stock_defer(sd_app_ft_start);
    return 2;
}
void sd_app_ft_start(void) {
    unsigned ready=sd_app_ft_current();
    if(ready && radio_available() && aprs_overlay_unload())native_ft_start();
    else {
        stock_chooser_close();ft_session=chooser=0;
        tell(ready?BUSY:NO_CARD);
    }
}

void sd_acars_function_placeholder(void) {
    extern void element_text(unsigned,unsigned,const char *,unsigned,unsigned,unsigned,unsigned,const int16_t *,unsigned,unsigned);
    extern void native_bezel(unsigned,unsigned,unsigned);
    extern void native_art(unsigned,unsigned,unsigned,unsigned,unsigned);
    const int16_t title[]={45,33},value[]={45,68};
    native_bezel(18,793,12);native_art(18,793,433,432,434);
    element_text(18,793,"ACARS",5,1,17,15,title,1,0);
    unsigned card=sd_app_card_ready();
    const char *s=card?"OFF":"No SD Card";
    element_text(18,793,s,card?3:10,1,card?14:10,27,value,1,0);
}
void sd_app_poll(void) {
    if(working && job==FT && (!home_available() || BYTE(0x20380431)==9))cancelled=1;
    if(working && !cancelled && TICKS-started>=5000) { cancelled=1;tell(TIMEOUT); }
    if(ft_session && !sd_app_ft_current()) {
        if(chooser && BYTE(0x204bd0f4))stock_chooser_close();
        chooser=0;native_ft_exit();ft_session=0;tell(REMOVED);
    }
    if(job==FT && done) {
        unsigned result=done-1;void *raw=completed;
        unsigned f=lock();
        if(!current() && !result)result=REMOVED;
        if(!result && !ft_session_state && !ft_tx_stage && home_available() && radio_available()) {
            uint8_t *bytes=(void *)(((uintptr_t)raw+31)&~31u);
            if(!ft_loaded) {
                for(unsigned i=0;i<FT_WORK_BYTES;++i)((uint8_t *)FT_WORK_RAM)[i]=bytes[32+i];
                for(unsigned i=0;i<FT_UI_BYTES;++i)((uint8_t *)FT_UI_RAM)[i]=bytes[32+FT_WORK_BYTES+i];
                for(uintptr_t p=FT_WORK_RAM&~31u;p<FT_UI_RAM+FT_UI_BYTES;p+=32)
                    __asm__ volatile("mcr p15,0,%0,c7,c11,1"::"r"(p):"memory");
                __asm__ volatile("dsb sy\n mcr p15,0,%0,c7,c5,0\n dsb sy\n isb"::"r"(0):"memory");
                ft_loaded=1;
            }
            ft_epoch=epoch;ft_session=1;
        } else if(!result) result=BUSY;
        completed=0;done=0;job=0;
        unlock(f);
        if(raw)radio_free(raw);
        tell(result);
        if(!result) { HALF(0x203e1b1a)=0x0202;stock_chooser_open(317,0xffff);chooser=1; }
    }
    if(chooser && ft_session_state)chooser=0;
    if(ft_session && !chooser && !ft_session_state && !ft_tx_stage)ft_session=0;
    if(chooser && !BYTE(0x204bd0f4) && TICKS-notice_at>500) {chooser=0;ft_session=0;}
    if(notice && notice!=LOADING && TICKS-notice_at>=6000)tell(OK);
}

/* Use the original caller strip so missing-card feedback participates in its
   ordinary redraw and erasure, with the native typeface in either layout. */
struct element { uint16_t flags,x,y,inner_x,inner_y,width,height; };
extern void previous_row_prepare(unsigned),previous_row_draw(unsigned,unsigned,unsigned);
extern unsigned previous_strip(unsigned),text_width(const char *,unsigned,unsigned,unsigned,unsigned);
extern void element_layout(struct element *,unsigned,unsigned);
extern void element_text(unsigned,unsigned,const char *,unsigned,unsigned,unsigned,unsigned,const int16_t *,unsigned,unsigned);
static const char *reason(void) {
    static const char *const text[]={"","No SD Card","APP missing","Invalid APP",
        "Memory full","Start failed","Loading...","SD removed","Radio busy","SD timeout"};
    return text[notice];
}
unsigned sd_app_strip(unsigned slot) { return (!slot && notice) || previous_strip(slot); }
void sd_app_row_prepare(unsigned slot) {
    previous_row_prepare(slot);
    if(notice) {
        volatile uint8_t *m=(void *)0x204bac6c;
        for(unsigned i=1;i<43;++i)m[i]=0;
        m[4]=notice;
    }
}
void sd_app_row_draw(unsigned e,unsigned color,unsigned frame) {
    if(!notice) {previous_row_draw(e,color,frame);return;}
    struct element rect;element_layout(&rect,0,e);
    const char *s=reason();unsigned n=0;while(s[n])++n;
    unsigned size=16,w=text_width(s,n,1,size,0);
    while(w>rect.width && size>9)w=text_width(s,n,1,--size,0);
    if(w>rect.width)return;
    unsigned style=BYTE(0x204bab61);
    int16_t at[]={style?0:(rect.width-w)/2,style?16:17};
    element_text(style==2?15:style==1?13:11,e,s,n,1,size,color,at,0,0);
}
