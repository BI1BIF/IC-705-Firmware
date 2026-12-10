/* Small resident shim. The exact regional network resource is verified before relocation. */
#include <stdint.h>
#include "net-layout.h"
#include "aprs-is-wlan.h"
extern void *net_alloc(unsigned);
extern void net_free(void *);
extern int net_open(const char *,unsigned,int *),net_read(int,void *,unsigned,unsigned *),net_close(int);
extern int radio_resource_matches(const uint8_t *,unsigned,const uint32_t *);
extern void net_prepare_original(void);
extern unsigned net_unload_original(void);
extern uint8_t *net_loaded_aprs;
static uint8_t *image;
static void *allocation;
static unsigned mounted,paused;
static uint32_t retry_at;
int net_loader_error;
static uint32_t now(void) { return *(volatile const uint32_t *)0x20381e08; }
static void sync_code(void *where,unsigned bytes)
{
    uintptr_t start=(uintptr_t)where&~31u,end=((uintptr_t)where+bytes+31)&~31u;
    for (;start<end;start+=32) __asm__ volatile("mcr p15,0,%0,c7,c11,1\nmcr p15,0,%0,c7,c5,1"::"r"(start):"memory");
    __asm__ volatile("dsb sy\nisb":::"memory");
}
static unsigned load(void)
{
    if (image) return 1;
    unsigned card=*(volatile const uint8_t *)0x20380172;
    if ((card!=3 && card!=4) || (int32_t)(now()-retry_at)<0) return 0;
    retry_at=now()+1000;int fd;
    if (net_open("C:\\IC-705\\" NET_RESOURCE,0,&fd)) { net_loader_error=-1;return 0; }
    void *raw=net_alloc(NET_FILE_BYTES+31);
    if (!raw) { net_close(fd);net_loader_error=-2;return 0; }
    uint8_t *base=(uint8_t *)(((uintptr_t)raw+31)&~31u);unsigned got=0;
    int rc=net_read(fd,base,NET_FILE_BYTES,&got),closed=net_close(fd);
    static const uint32_t expected[8]=NET_SHA;
    if (rc || closed || got!=NET_FILE_BYTES || !radio_resource_matches(base,NET_FILE_BYTES,expected)) {
        net_free(raw);net_loader_error=-3;return 0;
    }
    const uint16_t *rel=(const uint16_t *)(base+NET_IMAGE_BYTES);
    for (unsigned i=0;i<NET_RELOCS;++i) ((uint32_t *)base)[rel[i]]+=(uintptr_t)base-NET_LINK;
    sync_code(base,NET_IMAGE_BYTES);allocation=raw;image=base;retry_at=0;net_loader_error=0;return 1;
}
static unsigned release(void)
{
    if (!image) return 1;
    if (!((unsigned (*)(void))(image+NET_SUSPEND))()) return 0;
    void *raw=allocation;image=0;net_free(raw);return 1;
}
void net_loader_settings(void)
{
    if (load()) {
        ((void (*)(void))(image+NET_UI_OPEN))();return;
    }
    if (net_loaded_aprs) ((void (*)(unsigned))(net_loaded_aprs+NET_APRS_SHOW))(0);
}
void net_loader_prepare(void)
{
    unsigned card=*(volatile const uint8_t *)0x20380172;
    if (card!=3 && card!=4) mounted=0;
    unsigned safe=(*(volatile const uint8_t *)0x203e2128>>4)==7 && !*(volatile const uint8_t *)NET_DIGITAL_ACTIVE;
    if (safe && aprsis_wlan_ready() && ((!mounted && (card==3 || card==4)) || paused)) {
        mounted=1;paused=0;load();
    }
    if (image) {
        ((void (*)(void))(image+NET_PREPARE))();
        if (!((unsigned (*)(void))(image+NET_ENABLED))()) release();
    } else net_prepare_original();
}
unsigned net_loader_unload(void)
{
    uintptr_t caller=(uintptr_t)__builtin_return_address(0)&~1u;
    /* The APRS manager also unloads its RF decoder during ordinary idle polls. */
    unsigned rf_poll=(caller>=NET_PREPARE_START && caller<NET_PREPARE_END) ||
        (image && caller>=(uintptr_t)image+(NET_PREPARE&~1u) && caller<(uintptr_t)image+NET_COMPONENT_PREPARE_END);
    if (!rf_poll && !release()) return 0;
    if (!rf_poll) paused=1;
    return net_unload_original();
}
unsigned net_loader_back(void) { return image ? ((unsigned (*)(void))(image+NET_UI_BACK))() : 0; }
unsigned net_loader_keyboard(void) { return image ? ((unsigned (*)(void))(image+NET_UI_KEYBOARD))() : 0; }
