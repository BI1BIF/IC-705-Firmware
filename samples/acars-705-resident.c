/* Native entry points and one on-demand copy of the checked NOR payload. */
#include <stdint.h>
#include "acars-layout.h"
#include "acars-airband.h"

extern void *radio_alloc(unsigned);
extern void radio_free(void *);
extern void aprs_slot_quick(unsigned,unsigned);
extern unsigned acars_stock_poll(unsigned,unsigned,unsigned,unsigned);
extern unsigned acars_stock_function_action(unsigned);
extern void acars_stock_function_draw(const uint8_t *,unsigned);

uint8_t *acars_image;
static void *allocation;
static unsigned users;
#ifdef ACARS_SD
#include "ft-acars-layout.h"
extern unsigned sd_app_request(unsigned),sd_app_card_ready(void),sd_app_epoch(void);
extern void *sd_app_acars_take(void);
extern unsigned sd_app_taken_epoch;
static unsigned card_epoch,draw_attempt,quick_pending,quick_parent;
static unsigned card_current(void) { return sd_app_card_ready() && card_epoch==sd_app_epoch(); }
#ifdef ENTRY_START
static unsigned function_page_open(void)
{
    return *(volatile uint8_t *)0x204bab5d==3 && *(volatile uint8_t *)0x203e8500==1 &&
           !*(volatile uint16_t *)0x203e1a28;
}

/* A verified touch can complete after SD I/O, once its key sample is gone. */
static __attribute__((noinline, section(".acars_pending_start"))) void
finish_function_start(uint8_t *image)
{
    if (card_current() && function_page_open() && acars_airband_am() &&
        ((unsigned (*)(void))(image+ENTRY_START))())
        *(volatile uint8_t *)0x203806f7 |= 0x40;
}
#endif
static __attribute__((noinline)) void cache_image(uint32_t *out)
{
    for (uintptr_t p=(uintptr_t)out;p<(uintptr_t)out+ACARS_COPY_BYTES;p+=32)
        __asm__ volatile("mcr p15,0,%0,c7,c11,1"::"r"(p):"memory");
    __asm__ volatile("dsb sy\n mcr p15,0,%0,c7,c5,0\n dsb sy\n isb"::"r"(0):"memory");
}
#endif

static unsigned lock(void)
{
    unsigned flags;
    __asm__ volatile("mrs %0,cpsr\ncpsid i" : "=r"(flags) :: "memory");
    return flags;
}

static void unlock(unsigned flags)
{
    __asm__ volatile("msr cpsr_c,%0" :: "r"(flags) : "memory");
}

static uint8_t *pin(void)
{
    unsigned flags=lock();
    uint8_t *p=acars_image;
    if (p) ++users;
    unlock(flags);
    return p;
}

static void unpin(void)
{
    unsigned flags=lock();
    --users;
    unlock(flags);
}

static uint8_t *load(void)
{
#ifdef ACARS_SD
    sd_app_request(2);
    return 0;
#else
    unsigned flags=lock();
    if (users || acars_image) { unlock(flags); return 0; }
    ++users;
    unlock(flags);
#ifdef ACARS_SLOT_POINTER
    const uint32_t *source=*(const uint32_t *const volatile *)ACARS_SLOT_POINTER;
#else
    const uint32_t *source=(const uint32_t *)ACARS_NOR;
#endif
    unsigned check=2166136261u;
    for (unsigned i=0;i<BLOB_WORDS;++i)
        check=(check^source[i])*16777619u;
    if (check!=BLOB_HASH) { unpin(); return 0; }
    void *memory=radio_alloc(MEMORY_WORDS*4+31);
    if (!memory) { unpin(); return 0; }
    uint32_t *out=(uint32_t *)(((uintptr_t)memory+31)&~31u);
    ((void (*)(const uint32_t *,uint32_t *))ACARS_UNPACK)(source,out);
    for (unsigned i=COPY_WORDS;i<MEMORY_WORDS;++i) out[i]=0;
    for (unsigned i=FIXUP_WORD;i<BLOB_WORDS;++i)
        out[source[i]]+=(uintptr_t)out;
    for (uintptr_t p=(uintptr_t)out;p<(uintptr_t)(out+COPY_WORDS);p+=32)
        __asm__ volatile("mcr p15,0,%0,c7,c11,1"::"r"(p):"memory");
    __asm__ volatile("dsb sy\n mcr p15,0,%0,c7,c5,0\n dsb sy\n isb"::"r"(0):"memory");
    allocation=memory;
    flags=lock();
    acars_image=(uint8_t *)out;
    unlock(flags);
    return (uint8_t *)out;
#endif
}

void acars_gate_quick(unsigned id,unsigned parent)
{
    uint8_t *p=pin();
#ifdef ACARS_SD
    if (p && !card_current()) { unpin();p=0; }
    if (!p && id==1 && acars_airband_am()) {
        quick_pending=1;quick_parent=parent;
    }
#endif
    if (!p && id==1 && acars_airband_am())
        p=load();
    if (!p) {
        aprs_slot_quick(id,parent);
        return;
    }
    ((void (*)(unsigned,unsigned))(p+ENTRY_QUICK))(id,parent);
    unpin();
}

void acars_gate_function_draw(const uint8_t *frame,unsigned full)
{
    acars_stock_function_draw(frame,full);
    uint8_t *p=pin();
#ifdef ACARS_SD
    if (frame[53]!=2 || !acars_airband_am()) draw_attempt=0;
    if (!p && frame[53]==2 && acars_airband_am()) {
        if(!draw_attempt) {draw_attempt=1;load();}
        extern void sd_acars_function_placeholder(void);
        sd_acars_function_placeholder();
        return;
    }
#else
    if (!p && frame[53]==2 && acars_airband_am()) p=load();
#endif
    if (!p) return;
    ((void (*)(const uint8_t *,unsigned))(p+ENTRY_FUNCTION_DRAW))(frame,full);
    unpin();
}

unsigned acars_gate_function_action(unsigned action)
{
    uint8_t *p=pin();
#ifdef ACARS_SD
    if (p && !card_current()) {unpin();p=0;}
    if (!p && action==39 && acars_airband_am() &&
        *(volatile uint8_t *)0x20380431==24 && *(volatile uint8_t *)0x204bab5d==3 &&
        *(volatile uint8_t *)0x203e8500==1 && !*(volatile uint16_t *)0x203e1a28 &&
        *(volatile uint16_t *)0x204021b8==0x1c0) {
        extern unsigned sd_acars_start_pending;
        sd_acars_start_pending=1;load();return 1;
    }
#endif
    if (p) {
        unsigned handled=((unsigned (*)(unsigned))(p+ENTRY_FUNCTION_ACTION))(action);
        unpin();
        if (handled) return handled;
    }
    return acars_stock_function_action(action);
}

unsigned acars_gate_poll(unsigned r0,unsigned r1,unsigned r2,unsigned r3)
{
    unsigned result=acars_stock_poll(r0,r1,r2,r3);
#ifdef ACARS_SD
    extern unsigned sd_acars_start_pending;
#ifdef ENTRY_START
    if (sd_acars_start_pending && !function_page_open()) sd_acars_start_pending=0;
#endif
    void *raw=sd_app_acars_take();
    if(raw) {
        uint32_t *out=(void *)((((uintptr_t)raw+31)&~31u)+32);
        const uint32_t *rel=out+ACARS_COPY_BYTES/4;
        for(unsigned i=0;i<ACARS_RELOCS;++i)out[rel[i]]+=(uintptr_t)out;
        for(unsigned i=ACARS_COPY_BYTES/4;i<ACARS_MEM_BYTES/4;++i)out[i]=0;
        cache_image(out);
        allocation=raw;card_epoch=sd_app_taken_epoch;
        acars_image=(uint8_t *)out;
        if(quick_pending && *(volatile uint16_t *)0x203e1a28==1) {
            extern void stock_chooser_close(void);
            stock_chooser_close();acars_gate_quick(1,quick_parent);
        }
#ifdef ENTRY_START
        if(sd_acars_start_pending) finish_function_start((uint8_t *)out);
#else
        if(sd_acars_start_pending && card_current()) acars_gate_function_action(39);
#endif
        sd_acars_start_pending=quick_pending=0;
    }
#endif
    uint8_t *p=pin();
    if (!p) return result;
#ifdef ACARS_SD
    if(!card_current()) {
        ((void (*)(void))(p+ENTRY_QUICK_RESTORE))();
        ((void (*)(void))(p+ENTRY_STOP))();
    }
#endif
    unsigned idle=((unsigned (*)(void))(p+ENTRY_POLL))();
    unsigned flags=lock();
    void *retired=0;
    if (!--users && idle) {
        acars_image=0;
        retired=allocation;
        allocation=0;
    }
    unlock(flags);
    if (retired) radio_free(retired);
    return result;
}

void acars_gate_pcm(const int16_t *pcm)
{
#ifdef ACARS_SD
    if(!card_current()) return;
#endif
    /* AM receive claim is rejected while any other audio feature is active. */
    if (*(volatile uint8_t *)ACARS_OWNER!=2) return;
    uint8_t *p=pin();
    if (p) {
        ((void (*)(const int16_t *,unsigned))(p+ENTRY_PCM))(pcm,6);
        unpin();
    }
}

void acars_gate_frame(void)
{
    uint8_t *p=pin();
    if (p) {
        ((unsigned (*)(unsigned))(p+ENTRY_DISPLAY))(1);
        unpin();
    }
}

unsigned acars_705_key_input(void)
{
    uint8_t *p=pin();
    if (!p) return 0;
    unsigned handled=((unsigned (*)(void))(p+ENTRY_KEY))();
    unpin();
    return handled;
}

unsigned acars_705_touch_input(void)
{
    uint8_t *p=pin();
    if (!p) return 0;
    unsigned handled=((unsigned (*)(void))(p+ENTRY_TOUCH))();
    unpin();
    return handled;
}
