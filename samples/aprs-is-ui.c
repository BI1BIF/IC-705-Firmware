/* Native APRS network menus; all radio addresses are supplied by the regional linker. */
#include "aprs-is.h"
#include "aprs-is-wlan.h"
#include "aprs-j140-popup.h"
#include <stdint.h>
#include <string.h>
#include <stdarg.h>
/* Integer/text only: avoid newlib's private heap and reentrancy state. */
static int net_format(char *out,unsigned cap,const char *fmt,...)
{
    va_list args;va_start(args,fmt);unsigned n=0;
    while (*fmt) {
        if (*fmt!='%') { if (n+1<cap) out[n]=*fmt;++n;++fmt;continue; }
        ++fmt;unsigned precision=0xffffffff;
        if (*fmt=='.') { precision=0;++fmt;while (*fmt>='0' && *fmt<='9') precision=precision*10+*fmt++-'0'; }
        if (*fmt=='l') ++fmt;
        if (*fmt=='s') {
            const char *s=va_arg(args,const char *);
            for (unsigned i=0;i<precision && s[i];++i) { if (n+1<cap) out[n]=s[i];++n; }
        } else if (*fmt=='u') {
            unsigned value=va_arg(args,unsigned);char digits[10];unsigned k=0;
            do { digits[k++]='0'+value%10;value/=10; } while (value);
            while (k) { if (n+1<cap) out[n]=digits[k-1];++n;--k; }
        }
        if (*fmt) ++fmt;
    }
    if (cap) out[n<cap ? n : cap-1]=0;va_end(args);return n;
}
#define snprintf net_format
extern void net_native_open(unsigned,unsigned),net_native_back(void),net_defer(void (*)(void));
extern void net_editor_open(unsigned),net_editor_setup(unsigned,unsigned,const char *,unsigned,unsigned,unsigned (*)(const char *,uint8_t *));
extern void net_prior_prepare(void);
extern int net_file_open(const char *,unsigned,int *),net_file_read(int,void *,unsigned,unsigned *);
extern int net_file_write(int,const void *,unsigned,unsigned *),net_file_close(int);
extern unsigned net_gps_valid(void);
extern unsigned net_text_fit(const char *,unsigned,unsigned,unsigned,unsigned,unsigned);
extern void net_lat(char *,unsigned),net_lon(char *,unsigned);
extern uint8_t *net_aprs_loaded;
extern uintptr_t net_rf_load(void);
extern uint32_t is_now(void),is_lock(void);
extern void is_unlock(uint32_t);

enum { ROOT, NETWORK, TOGGLE, RANGE, INTERVAL, STATIONS, DETAIL, NOTICE };
enum { MASTER, RECEIVE, UPLOAD, HOST, PORT, CALL, PASS, RADIUS, PERIOD, VIEW };
enum { PICK_A=190,PICK_B=191,CHILD=192,LAST=211,CACHE=16 };
typedef struct { uint32_t w[18]; } row;
static row *const menus=(row *)NET_MENU;
static row saved[LAST-PICK_A+1];
static uint16_t ids[CACHE];
static unsigned leased,page,choice,initial_choice,selector=PICK_B,field,editing,accepted,pending,delegated;
static unsigned dirty,loaded_card,sequence,enabled,reconfigure,session_started;
static uint32_t next_poll,next_save,last_draw;
static uint32_t wlan_since,wlan_ip;
static unsigned wlan_seen;
static uint32_t revision,painted;
static char labels[CACHE][64],edit_value[64],message[64];
static struct aprsis_config cfg={.host="asia.aprs2.net",.passcode="-1",.port=14580,
    .radius_km=50,.interval_ms=300000,.receive=1,.symbol={'/','>'},.comment="IC-705 WiFi"};
struct station { char call[10],lat[9],lon[10],comment[44],symbol[3];uint32_t tick; };
static struct station stations[CACHE];
static unsigned station_count,detail_index;
static char selected_call[10];
static const unsigned ranges[]={10,25,50,100,200};
static const unsigned periods[]={1,3,5,10,30};
static const char *const states[]={"OFF","Starting","DNS","Connecting","Login","Receive only","Verified","Retrying","WLAN driver error","Authentication failed","Waiting for WiFi"};
static void show(unsigned next);
static void card_poll(void);
static void restore(void)
{
    if (!leased) return;
    for (unsigned i=PICK_A;i<=LAST;++i) menus[i]=saved[i-PICK_A];
    leased=0;
}
static void borrow(void)
{
    restore();for (unsigned i=PICK_A;i<=LAST;++i) saved[i-PICK_A]=menus[i];leased=1;
}
static unsigned initial(void) { return initial_choice; }
static unsigned visible(unsigned n) { (void)n;return 0; }
static unsigned select_row(void);
static void picker(const char *title,unsigned count)
{
    initial_choice=choice;borrow();selector=selector==PICK_A ? PICK_B : PICK_A;
    if (!count) count=1;
    for (unsigned i=0;i<count;++i) {
        unsigned n=strlen(labels[i]);
        if (net_text_fit(labels[i],n,1,18,0,292)<n) {
            n=net_text_fit(labels[i],n,1,18,0,272);
            memcpy(labels[i]+n,"...",4);
        }
        ids[i]=CHILD+i;menus[ids[i]]=menus[93];
        menus[ids[i]].w[2]=0;
        menus[ids[i]].w[13]=menus[ids[i]].w[15]=(uintptr_t)labels[i];
    }
    row *r=&menus[selector];*r=menus[12];((uint8_t *)r)[1]=count-1;
    r->w[7]|=1;r->w[1]=(uintptr_t)initial;r->w[3]=(uintptr_t)select_row;
    r->w[5]=(uintptr_t)visible;r->w[6]=0;r->w[8]=(uintptr_t)&choice;r->w[9]=0;
    r->w[12]=r->w[14]=(uintptr_t)title;r->w[17]=(uintptr_t)ids;
    *(volatile uint16_t *)0x203e1b1a=0x0202;net_native_open(selector,0xffff);
}
static void show(unsigned next)
{
    page=next;unsigned count=0;const char *title="APRS Network";
    if (page==ROOT) {
        static const char *const names[]={"RX Alert","Beacon SSID","Auto Beacon","Beacon Interval","TX Path","Beacon Symbol","Beacon Comment","Network / iGate"};
        title="APRS";count=8;for (unsigned i=0;i<count;++i) snprintf(labels[i],64,"%s",names[i]);
    } else if (page==NETWORK) {
        const char *on[]={(enabled ? "ON" : "OFF"),(cfg.receive ? "ON" : "OFF"),(cfg.upload ? "ON" : "OFF")};
        snprintf(labels[0],64,"Network  %s",on[0]);snprintf(labels[1],64,"Nearby RX  %s",on[1]);
        snprintf(labels[2],64,"Upload My Position  %s",on[2]);
        snprintf(labels[3],64,"Server  %.40s",cfg.host);snprintf(labels[4],64,"Port  %u",cfg.port);
        snprintf(labels[5],64,"Callsign  %s",cfg.call[0] ? cfg.call : "Set callsign");
        snprintf(labels[6],64,"Passcode  %s",strcmp(cfg.passcode,"-1") ? "*****" : "RX only");
        snprintf(labels[7],64,"Range  %u km",cfg.radius_km);snprintf(labels[8],64,"Upload Interval  %lu min",(unsigned long)(cfg.interval_ms/60000));
        snprintf(labels[9],64,"Nearby Stations  %u",station_count);
        unsigned state=aprsis_status.state;if (state>IS_WAIT_WLAN) state=IS_DRIVER_ERROR;
        snprintf(labels[10],64,"Status  %s",states[state]);
        snprintf(labels[11],64,"Config  %s",dirty ? "Save pending" : loaded_card ? "Saved on SD" : "No SD card");count=12;
    } else if (page==TOGGLE) {
        snprintf(labels[0],64,"OFF");snprintf(labels[1],64,"ON");count=2;
    } else if (page==RANGE || page==INTERVAL) {
        for (unsigned i=0;i<5;++i) snprintf(labels[i],64,page==RANGE ? "%u km" : "%u min",page==RANGE ? ranges[i] : periods[i]);count=5;
    } else if (page==STATIONS) {
        title="Nearby Stations (IS)";count=station_count;
        for (unsigned i=0;i<count;++i) {
            unsigned age=(is_now()-stations[i].tick)/1000;
            snprintf(labels[i],64,"IS  %s  %us%s",stations[i].call,age,age>=1800 ? " STALE" : "");
        }
        if (!count) { snprintf(labels[0],64,"%s",enabled ? "Waiting for positions" : "Network is OFF");count=1; }
    } else if (page==DETAIL && detail_index<station_count) {
        struct station *s=&stations[detail_index];title="Network Position (IS)";
        snprintf(selected_call,sizeof(selected_call),"%s",s->call);
        snprintf(labels[0],64,"IS  %s",s->call);snprintf(labels[1],64,"%s  %s",s->lat,s->lon);
        snprintf(labels[2],64,"Updated %lu s ago",(unsigned long)((is_now()-s->tick)/1000));
        snprintf(labels[3],64,"%.43s",s->comment);count=4;
    } else { page=NOTICE;snprintf(labels[0],64,"%s",message);count=1; }
    painted=revision;last_draw=is_now();picker(title,count);
}
void net_ui_open(void) { card_poll();choice=0;show(ROOT); }
static void notice(const char *text) { snprintf(message,64,"%s",text);choice=0;show(NOTICE); }
static void changed(void) { dirty=1;reconfigure=1;next_save=0; }
static void edit(unsigned which)
{
    field=which;editing=1;accepted=0;
    if (which==HOST) snprintf(edit_value,64,"%s",cfg.host);
    if (which==CALL) snprintf(edit_value,64,"%s",cfg.call);
    if (which==PASS) snprintf(edit_value,64,"%s",cfg.passcode);
    if (which==PORT) snprintf(edit_value,64,"%u",cfg.port);
    restore();net_native_back();net_editor_open(349);
}
static unsigned save_edit(const char *text,uint8_t *action)
{
    unsigned max=field==HOST ? 63 : field==CALL ? 9 : 5,n=0;
    while (n<max && text[n]) ++n;
    while (n && text[n-1]==' ') --n;
    if (!n) { *action=0;return 0; }
    unsigned number=0;
    for (unsigned i=0;i<n;++i) {
        unsigned c=(uint8_t)text[i];
        if (field==CALL && c>='a' && c<='z') c-=32;
        if (field==PORT || field==PASS) {
            if (!(field==PASS && n==2 && text[0]=='-' && text[1]=='1')) {
                if (c<'0' || c>'9') { *action=0;return 0; }
                number=number*10+c-'0';
            }
        } else if (!((c>='A' && c<='Z')||(c>='a' && c<='z')||(c>='0' && c<='9')||c=='-'||(field==HOST && c=='.'))) { *action=0;return 0; }
        edit_value[i]=c;
    }
    edit_value[n]=0;
    if ((field==PORT && (!number || number>65535)) || (field==PASS && number>32767)) { *action=0;return 0; }
    if (field==CALL) {
        struct aprsis_config check=cfg;memcpy(check.call,edit_value,n+1);
        check.receive=1;check.upload=0;
        if (!aprsis_config_valid(&check)) { *action=0;return 0; }
    }
    if (field==HOST) snprintf(cfg.host,sizeof(cfg.host),"%s",edit_value);
    if (field==CALL) snprintf(cfg.call,sizeof(cfg.call),"%.9s",edit_value);
    if (field==PASS) {
        snprintf(cfg.passcode,sizeof(cfg.passcode),"%.5s",edit_value);
        if (!strcmp(cfg.passcode,"-1")) cfg.upload=0;
    }
    if (field==PORT) cfg.port=number;
    accepted=1;changed();*action=4;return 1;
}
unsigned net_ui_keyboard(void)
{
    if (!editing) return 0;
    unsigned length=field==HOST ? 63 : field==CALL ? 9 : 5;
    char text[64];unsigned n=strlen(edit_value);
    for (unsigned i=0;i<length;++i) text[i]=i<n ? edit_value[i] : ' ';
    net_editor_setup(62,0,text,length,2,save_edit);return 1;
}
static void apply(void)
{
    pending=0;
    if (page==ROOT) {
        if (choice==7) { choice=0;show(NETWORK);return; }
        uint8_t *base=net_aprs_loaded;
        if (!base) base=(uint8_t *)net_rf_load();
        if (!base) { notice("APRS not available");return; }
        unsigned selected=choice;delegated=selected+1;restore();
        ((void (*)(unsigned))(base+NET_APRS_SHOW))(0);
        *(unsigned *)(base+NET_APRS_CHOICE)=selected;
        ((void (*)(void))(base+NET_APRS_APPLY))();return;
    }
    if (page==NETWORK) {
        field=choice;
        if (choice<=UPLOAD) { choice=field==MASTER ? enabled : field==RECEIVE ? cfg.receive : cfg.upload;show(TOGGLE); }
        else if (choice<=PASS) edit(choice);
        else if (choice==RADIUS || choice==PERIOD) { choice=0;show(field==RADIUS ? RANGE : INTERVAL); }
        else if (choice==VIEW) { choice=0;show(STATIONS); }
    } else if (page==TOGGLE) {
        if (field==MASTER) enabled=choice;
        else if (field==RECEIVE) cfg.receive=choice;
        else if (choice && !strcmp(cfg.passcode,"-1")) { notice("Set APRS-IS passcode first");return; }
        else cfg.upload=choice;
        changed();choice=field;show(NETWORK);
    } else if (page==RANGE || page==INTERVAL) {
        if (choice<5) { if (page==RANGE) cfg.radius_km=ranges[choice];else cfg.interval_ms=periods[choice]*60000;changed(); }
        choice=field;show(NETWORK);
    } else if (page==STATIONS && station_count) { detail_index=choice;choice=0;show(DETAIL); }
}
static unsigned select_row(void)
{
    if (page==DETAIL || page==NOTICE || (page==STATIONS && !station_count)) return 0;
    pending=1;net_defer(apply);return 1;
}
unsigned net_ui_back(void)
{
    if (editing) return 0;
    unsigned id=*(volatile uint16_t *)0x203e1a28;
    if (leased && id!=PICK_A && id!=PICK_B && !editing && !pending) restore();
    if (!leased || (id!=PICK_A && id!=PICK_B)) return 0;
    if (pending) return 1;
    if (page==ROOT) { restore();return 0; }
    if (page==NETWORK) { choice=7;show(ROOT); }
    else if (page==DETAIL) { for (unsigned i=0;i<station_count;++i) if (!strcmp(stations[i].call,selected_call)) choice=i;show(STATIONS); }
    else { choice=field;show(NETWORK); }
    return 1;
}
static uint32_t checksum(const void *data,unsigned bytes)
{
    uint32_t sum=2166136261u;const uint8_t *p=data;
    while (bytes--) sum=(sum^*p++)*16777619u;return sum;
}
struct record { uint32_t magic,version,size,seq,on;struct aprsis_config cfg;uint32_t sum; };
static unsigned transfer(struct record *r,unsigned bank,unsigned writing)
{
    char path[]="C:\\IC-705\\ISNET0.CFG";path[15]='0'+bank;
    int fd;unsigned bytes=0;
    if (net_file_open(path,writing ? 0x201 : 0,&fd)) return 0;
    int rc=writing ? net_file_write(fd,r,sizeof(*r),&bytes) : net_file_read(fd,r,sizeof(*r),&bytes);
    int closed=net_file_close(fd);return !rc && !closed && bytes==sizeof(*r);
}
static unsigned valid_record(const struct record *r)
{
    if (r->magic!=0x53495241 || r->version!=1 || r->size!=sizeof(*r) || r->on>1 ||
        r->sum!=checksum(r,__builtin_offsetof(struct record,sum))) return 0;
    struct aprsis_config check=r->cfg;
    if (!check.call[0]) memcpy(check.call,"N0CALL",7);
    if (!check.receive && !check.upload) check.receive=1;
    return aprsis_config_valid(&check);
}
static void card_poll(void)
{
    unsigned card=*(volatile const uint8_t *)0x20380172;
    if (card!=3 && card!=4) { loaded_card=0;return; }
    if (!loaded_card) {
        struct record r,best;unsigned found=0;
        for (unsigned i=0;i<2;++i) if (transfer(&r,i,0) && valid_record(&r) && (!found || (int32_t)(r.seq-best.seq)>0)) { best=r;found=1; }
        loaded_card=1;sequence=found ? best.seq : 0;
        if (found && !dirty) { cfg=best.cfg;enabled=best.on;reconfigure=1; }
    }
    if (dirty && (int32_t)(is_now()-next_save)>=0) {
        struct record r={.magic=0x53495241,.version=1,.size=sizeof(r),.seq=sequence+1,.on=enabled,.cfg=cfg};
        r.sum=checksum(&r,__builtin_offsetof(struct record,sum));
        if (transfer(&r,r.seq&1,1)) { sequence=r.seq;dirty=0; } else next_save=is_now()+5000;
    }
}
static int32_t decimal(const char *p,unsigned width)
{
    unsigned degree=0,minutes=0;
    for (unsigned i=0;i<width+6;++i) {
        if (p[i]<'0' || p[i]>'9') return 0x7fffffff;
        if (i<width) degree=degree*10+p[i]-'0';else minutes=minutes*10+p[i]-'0';
    }
    if (minutes>=600000 || degree>(width==2 ? 90u : 180u)) return 0x7fffffff;
    int32_t value=degree*100000+(minutes+3)/6;
    char hemi=p[width+6];if (hemi=='S'||hemi=='W') value=-value;
    else if (hemi!='N' && hemi!='E') return 0x7fffffff;return value;
}
static void gps_poll(void)
{
    unsigned source=*(volatile const uint8_t *)0x203eb16c;
    unsigned valid=source==2 || (source==1 && net_gps_valid() && *(volatile const uint8_t *)0x2038130e>115);
    char lat[9],lon[10];int32_t a=0,b=0;
    if (valid) { net_lat(lat,source==2);net_lon(lon,source==2);a=decimal(lat,2);b=decimal(lon,3); }
    aprsis_fix(a,b,valid,source==2);
}
static void consume(void)
{
    char line[APRSIS_LINE];struct popup_packet p;
    for (unsigned n=0;n<APRSIS_QUEUE && aprsis_next_line(line);++n) {
        if (!aprsis_decode(line,&p) || p.kind>PERSONAL || !p.latitude[0] || !p.longitude[0]) continue;
        unsigned i=0;
        for (;i<station_count;++i) if (!strcmp(stations[i].call,p.station)) break;
        if (i==station_count) {
            if (station_count<CACHE) ++station_count;
            else { i=0;for (unsigned k=1;k<CACHE;++k) if ((uint32_t)(is_now()-stations[k].tick)>(uint32_t)(is_now()-stations[i].tick)) i=k; }
        }
        struct station *s=&stations[i];snprintf(s->call,10,"%s",p.station);
        memcpy(s->lat,p.latitude,9);memcpy(s->lon,p.longitude,10);memcpy(s->symbol,p.symbol,3);
        snprintf(s->comment,44,"%.43s",p.comment);s->tick=is_now();++revision;
    }
}
void net_prepare(void)
{
    net_prior_prepare();
    if (delegated) {
        uint8_t *base=net_aprs_loaded;
        if (!base || !((unsigned (*)(void))(base+NET_APRS_BUSY))()) delegated=0;
        else if (*(unsigned *)(base+NET_APRS_LEASED) && !*(unsigned *)(base+NET_APRS_PAGE) &&
                 *(volatile uint16_t *)0x203e1a28==*(unsigned *)(base+NET_APRS_SETTINGS_ID)) {
            ((void (*)(void))(base+NET_APRS_RESTORE))();
            choice=delegated-1;delegated=0;show(ROOT);
        }
    }
    if (editing && *(volatile uint16_t *)0x203e84c9!=349) { editing=0;choice=field;show(NETWORK); }
    consume();
    unsigned current=*(volatile uint16_t *)0x203e1a28;
    if (leased && current!=PICK_A && current!=PICK_B && !editing && !pending) restore();
    if ((int32_t)(is_now()-next_poll)>=0) {
        next_poll=is_now()+500;card_poll();gps_poll();
        unsigned ready=aprsis_wlan_ready();uint32_t ip=aprsis_wlan_ipv4();
        if (!ready) wlan_seen=0;
        else if (!wlan_seen || ip!=wlan_ip) { wlan_seen=1;wlan_since=is_now();wlan_ip=ip; }
        ready=ready && (uint32_t)(is_now()-wlan_since)>=1000;
        if (reconfigure || !enabled || !ready) {
            aprsis_stop();
            if (!aprsis_busy()) {
                reconfigure=0;session_started=0;
                if (!enabled) aprsis_status.state=IS_OFF;
                else if (!ready) { aprsis_status.state=IS_WAIT_WLAN;aprsis_status.error=0; }
            }
        }
        if (enabled && ready && !session_started && !reconfigure && !aprsis_busy()) {
            int rc=aprsis_start(&cfg);session_started=rc==0;
            if (rc && aprsis_status.state!=IS_WAIT_WLAN) { aprsis_status.error=rc;aprsis_status.state=IS_OFF; }
        }
    }
    unsigned id=*(volatile uint16_t *)0x203e1a28;
    if (leased && (id==PICK_A || id==PICK_B) && !pending && !editing &&
        (page==NETWORK || page==STATIONS || page==DETAIL) && (revision!=painted || is_now()-last_draw>=1000)) {
        const volatile uint8_t *touch=(const volatile uint8_t *)0x203e1f23;
        if (touch[0] || !(touch[1]|touch[2]|touch[3]|touch[4])) show(page);
    }
}
unsigned net_enabled(void) { return enabled; }
unsigned net_suspend(void)
{
    if (leased || editing || pending || dirty || delegated) return 0;
    aprsis_stop();
    if (aprsis_busy()) return 0;
    return 1;
}
