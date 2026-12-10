/* Bounded APRS-IS client. Platform bindings are in the private prototype adapter. */
#include "aprs-is.h"
#include <stddef.h>
#include <string.h>

extern int is_dns(const char *, unsigned, uint32_t *);
extern int is_socket(void), is_connect(int, uint32_t, unsigned);
extern int is_send(int, const void *, unsigned), is_recv(int, void *, unsigned), is_close(int);
extern uint32_t is_now(void), is_lock(void);
extern void is_unlock(uint32_t), is_sleep(unsigned), is_free(void *);
extern void *is_alloc(unsigned);
extern unsigned is_thread(const uintptr_t *);
#ifdef APRS_IS_MODULE
extern void is_finish(volatile unsigned *) __attribute__((noreturn));
extern unsigned is_network_driver_ready(void);
extern uint32_t is_network_probe(void);
#else
static unsigned is_network_driver_ready(void) { return 1; }
static uint32_t is_network_probe(void) { return 1; }
#endif

volatile struct aprsis_status aprsis_status;
static volatile unsigned busy, stopped;
static char lines[APRSIS_QUEUE][APRSIS_LINE];
static unsigned written, read_index;
static struct { int32_t lat, lon; uint32_t tick; unsigned valid, fixed; } fix;
struct work {
    struct aprsis_config cfg;
    char line[APRSIS_LINE], tx[APRSIS_LINE];
    unsigned used, discard;
};
static struct work *active;

static unsigned text_length(const char *p, unsigned cap)
{
    unsigned n=0;
    while (n<cap && p[n]) ++n;
    return n;
}
static unsigned alnum(unsigned c)
{
    return (c>='A' && c<='Z') || (c>='0' && c<='9');
}
unsigned aprsis_config_valid(const struct aprsis_config *c)
{
    unsigned n=text_length(c->host,sizeof(c->host));
    if (!n || n==sizeof(c->host) || !c->port || c->receive>1 || c->upload>1 ||
        (!c->receive && !c->upload) || !c->radius_km || c->radius_km>1000 ||
        c->interval_ms<60000 || c->interval_ms>3600000) return 0;
    for (unsigned i=0;i<n;++i) {
        unsigned ch=(unsigned char)c->host[i];
        if (!alnum(ch) && !(ch>='a' && ch<='z') && ch!='.' && ch!='-') return 0;
    }
    n=text_length(c->call,sizeof(c->call));
    if (n<3 || n==sizeof(c->call)) return 0;
    unsigned stem=0;
    while (stem<n && alnum((unsigned char)c->call[stem])) ++stem;
    if (stem<3 || stem>6) return 0;
    if (stem<n) {
        if (c->call[stem]!='-' || n-stem<2 || n-stem>3) return 0;
        unsigned ssid=0;
        for (unsigned i=stem+1;i<n;++i) {
            if (c->call[i]<'0' || c->call[i]>'9') return 0;
            ssid=ssid*10+c->call[i]-'0';
        }
        if (!ssid || ssid>15) return 0;
    }
    n=text_length(c->passcode,sizeof(c->passcode));
    if (!n || n==sizeof(c->passcode)) return 0;
    if (strcmp(c->passcode,"-1")) {
        for (unsigned i=0;i<n;++i) if (c->passcode[i]<'0' || c->passcode[i]>'9') return 0;
    } else if (c->upload) return 0;
    n=text_length(c->comment,sizeof(c->comment));
    if (n==sizeof(c->comment) || (c->symbol[0]!='/' && c->symbol[0]!='\\' && !alnum(c->symbol[0])) ||
        c->symbol[1]<33 || c->symbol[1]>126) return 0;
    for (unsigned i=0;i<n;++i) if ((unsigned char)c->comment[i]<32 || (unsigned char)c->comment[i]>126) return 0;
    return 1;
}

void aprsis_fix(int32_t lat, int32_t lon, unsigned valid, unsigned fixed)
{
    unsigned flags=is_lock();
    fix.lat=lat;fix.lon=lon;fix.tick=is_now();fix.fixed=!!fixed;
    fix.valid=valid && lat>=-9000000 && lat<=9000000 && lon>=-18000000 && lon<=18000000;
    is_unlock(flags);
}
static unsigned snapshot(int32_t *lat,int32_t *lon)
{
    unsigned flags=is_lock();
    unsigned valid=fix.valid && (fix.fixed || (uint32_t)(is_now()-fix.tick)<5000);
    *lat=fix.lat;*lon=fix.lon;
    is_unlock(flags);
    return valid;
}
unsigned aprsis_busy(void) { return __atomic_load_n(&busy,__ATOMIC_ACQUIRE); }
void aprsis_stop(void) { __atomic_store_n(&stopped,1,__ATOMIC_RELEASE); }
static unsigned cancelled(void) { return __atomic_load_n(&stopped,__ATOMIC_ACQUIRE); }
static unsigned pending(int n) { return n==-11 || n==-114 || n==-2000; }
static int expired(uint32_t end) { return (int32_t)(is_now()-end)>=0; }
static int pause_for(unsigned ms)
{
    uint32_t end=is_now()+ms;
    while (!cancelled() && !expired(end)) is_sleep(20);
    return !cancelled();
}
static char *append(char *p,const char *s)
{
    while (*s) *p++=*s++;
    return p;
}
static char *number(char *p,unsigned n,unsigned width)
{
    char tmp[10];unsigned used=0;
    do { tmp[used++]='0'+n%10;n/=10; } while (n);
    while (used<width) tmp[used++]='0';
    while (used) *p++=tmp[--used];
    return p;
}
static char *degrees(char *p,int32_t n)
{
    if (n<0) { *p++='-';n=-n; }
    p=number(p,(unsigned)n/100000,1);*p++='.';
    return number(p,(unsigned)n%100000,5);
}
static char *filter(char *p,int32_t lat,int32_t lon,unsigned km)
{
    p=append(p,"filter r/");p=degrees(p,lat);*p++='/';
    p=degrees(p,lon);*p++='/';return number(p,km,1);
}
static unsigned login(struct work *w,int32_t lat,int32_t lon,unsigned valid)
{
    char *p=append(w->tx,"user ");p=append(p,w->cfg.call);
    p=append(p," pass ");p=append(p,w->cfg.passcode);
    p=append(p," vers IC705LAB 0.1");
    if (w->cfg.receive && valid) { *p++=' ';p=filter(p,lat,lon,w->cfg.radius_km); }
    p=append(p,"\r\n");return p-w->tx;
}
static char *coordinate(char *p,int32_t value,unsigned width,char positive,char negative)
{
    unsigned n=value<0 ? (unsigned)-value : (unsigned)value;
    unsigned centiminutes=((n%100000)*6000+50000)/100000;
    unsigned degree=n/100000+centiminutes/6000;centiminutes%=6000;
    p=number(p,degree,width);p=number(p,centiminutes/100,2);*p++='.';
    p=number(p,centiminutes%100,2);*p++=value<0 ? negative : positive;return p;
}
static unsigned position(struct work *w,int32_t lat,int32_t lon)
{
    char *p=append(w->tx,w->cfg.call);p=append(p,">APRS,TCPIP*:!");
    p=coordinate(p,lat,2,'N','S');*p++=w->cfg.symbol[0];
    p=coordinate(p,lon,3,'E','W');*p++=w->cfg.symbol[1];
    p=append(p,w->cfg.comment);p=append(p,"\r\n");return p-w->tx;
}
static int send_all(int fd,const char *p,unsigned count)
{
    uint32_t end=is_now()+12000;
    while (count && !cancelled() && !expired(end)) {
        int n=is_send(fd,p,count);
        if (n>0 && (unsigned)n<=count) { p+=n;count-=n; }
        else if (pending(n)) is_sleep(20);
        else return n<0 ? n : -104;
    }
    return !count ? 0 : cancelled() ? -125 : -110;
}
static int close_socket(int fd)
{
    uint32_t end=is_now()+500;
    int rc;
    do { rc=is_close(fd);if (rc!=-2000) break;is_sleep(20); } while (!expired(end));
    return rc;
}

unsigned aprsis_next_line(char line[APRSIS_LINE])
{
    unsigned r=__atomic_load_n(&read_index,__ATOMIC_RELAXED);
    if (r==__atomic_load_n(&written,__ATOMIC_ACQUIRE)) return 0;
    unsigned n=text_length(lines[r%APRSIS_QUEUE],APRSIS_LINE-1);
    memcpy(line,lines[r%APRSIS_QUEUE],n+1);
    __atomic_store_n(&read_index,r+1,__ATOMIC_RELEASE);
    return n;
}
static void receive_line(struct work *w,const char *p,unsigned n)
{
    unsigned source=0,dest=0;
    while (source<n && alnum((unsigned char)p[source])) ++source;
    if (!source || source>6) goto bad;
    if (source<n && p[source]=='-') {
        ++source;unsigned first=source;
        while (source<n && alnum((unsigned char)p[source])) ++source;
        if (source==first || source-first>2) goto bad;
    }
    if (source>=n || p[source]!='>') goto bad;
    for (unsigned i=source+1;i<n;++i) {
        if (p[i]==':') { dest=i;break; }
        if ((unsigned char)p[i]<33 || (unsigned char)p[i]>126 || p[i]=='>') goto bad;
    }
    if (!dest || dest==source+1 || dest+1==n) goto bad;
    unsigned seq=__atomic_load_n(&written,__ATOMIC_RELAXED);
    if ((unsigned)(seq-__atomic_load_n(&read_index,__ATOMIC_ACQUIRE))>=APRSIS_QUEUE) goto bad;
    memcpy(lines[seq%APRSIS_QUEUE],w->line,n);lines[seq%APRSIS_QUEUE][n]=0;
    __atomic_store_n(&written,seq+1,__ATOMIC_RELEASE);
    ++aprsis_status.received;return;
bad:
    ++aprsis_status.dropped;
}
static unsigned authentication(struct work *w,unsigned n)
{
    const char *prefix="# logresp ";unsigned len=10,call=text_length(w->cfg.call,10);
    if (n<len+call+10 || memcmp(w->line,prefix,len) || memcmp(w->line+len,w->cfg.call,call) ||
        w->line[len+call]!=' ') return 0;
    const char *state=w->line+len+call+1;
    if (!strncmp(state,"verified,",9)) return 2;
    if (n>=len+call+12 && !strncmp(state,"unverified,",11)) return 1;
    return 0;
}
static int connected(struct work *w,int fd,uint32_t address)
{
    unsigned sent_login=0,auth=0,center_valid=0;
    int32_t center_lat=0,center_lon=0;
    uint32_t last_rx=is_now(),deadline=last_rx+12000,next_upload=last_rx,next_filter=last_rx;
    uint32_t next_network=last_rx+2000;
    w->used=w->discard=0;
    aprsis_status.state=IS_LOGIN;
    while (!cancelled()) {
        if (expired(next_network)) {
            if (is_network_probe()!=address) return -100;
            next_network=is_now()+2000;
        }
        uint8_t incoming[128];
        int count=is_recv(fd,incoming,sizeof(incoming));
        if (count==0) return -104;
        if (count<0 && !pending(count)) return count;
        if (count>(int)sizeof(incoming)) return -90;
        for (int i=0;i<count;++i) {
            unsigned ch=incoming[i];
            if (ch=='\n') {
                unsigned n=w->used;
                if (n && w->line[n-1]=='\r') --n;
                if (n>APRSIS_LINE-2) w->discard=1;
                if (!w->discard && n) {
                    w->line[n]=0;
                    if (!sent_login) {
                        if (w->line[0]!='#') return -71;
                        center_valid=snapshot(&center_lat,&center_lon);
                        int rc=send_all(fd,w->tx,login(w,center_lat,center_lon,center_valid));
                        if (rc) return rc;
                        sent_login=1;deadline=is_now()+12000;
                    } else if (w->line[0]=='#') {
                        unsigned a=authentication(w,n);
                        if (a) {
                            auth=a;aprsis_status.state=a==2 ? IS_VERIFIED : IS_RECEIVE_ONLY;
                            if (a==1 && w->cfg.upload) aprsis_status.error=-13;
                            if (a==1 && !w->cfg.receive) return -13;
                        }
                    } else if (auth && w->cfg.receive) {
                        int32_t lat,lon;
                        if (snapshot(&lat,&lon)) receive_line(w,w->line,n);
                    }
                } else if (w->discard) ++aprsis_status.dropped;
                w->used=w->discard=0;
            } else if (!w->discard) {
                if (w->used>=APRSIS_LINE-1 || ch==0 || ch==127 || (ch<32 && ch!='\r')) w->discard=1;
                else w->line[w->used++]=ch;
            }
        }
        if (count>0) last_rx=is_now();
        if ((!auth && expired(deadline)) || (uint32_t)(is_now()-last_rx)>=180000) return -110;
        if (auth) {
            int32_t lat,lon;unsigned valid=snapshot(&lat,&lon);
            if (w->cfg.receive && expired(next_filter) && (valid!=center_valid ||
                (valid && (lat!=center_lat || lon!=center_lon)))) {
                char *p=w->tx;*p++='#';
                p=valid ? filter(p,lat,lon,w->cfg.radius_km) : append(p,"filter default");
                p=append(p,"\r\n");int rc=send_all(fd,w->tx,p-w->tx);if (rc) return rc;
                center_valid=valid;center_lat=lat;center_lon=lon;next_filter=is_now()+60000;
            }
            if (auth==2 && w->cfg.upload && valid && expired(next_upload)) {
                int rc=send_all(fd,w->tx,position(w,lat,lon));if (rc) return rc;
                ++aprsis_status.uploaded;next_upload=is_now()+w->cfg.interval_ms;
            }
        }
        is_sleep(20);
    }
    return -125;
}
void aprsis_worker(void)
{
    struct work *w=active;unsigned backoff=1000;
    while (!cancelled()) {
        uint32_t address=is_network_probe();
        if (!address) {
            aprsis_status.state=IS_WAIT_WLAN;
            if (!pause_for(500)) break;
            continue;
        }
        if (aprsis_status.state==IS_WAIT_WLAN || aprsis_status.state==IS_STARTING) {
            aprsis_status.state=IS_WAIT_WLAN;
            if (!pause_for(1000)) break;
            if (is_network_probe()!=address) continue;
        }
        uint32_t ip=0;int fd=-1,rc;
        aprsis_status.state=IS_DNS;
        rc=is_dns(w->cfg.host,text_length(w->cfg.host,64),&ip);
        if (!rc && !ip) rc=-2;
        if (!rc && !cancelled()) {
            fd=is_socket();
            if (fd<0) rc=fd;
            else {
                aprsis_status.state=IS_CONNECTING;
                uint32_t deadline=is_now()+12000;
                do {
                    rc=is_connect(fd,ip,w->cfg.port);
                    if (!rc || !pending(rc) || cancelled()) break;
                    is_sleep(20);
                } while (!expired(deadline));
                if (pending(rc)) rc=-110;
                if (!rc && !cancelled()) rc=connected(w,fd,address);
                int closed=close_socket(fd);
                if (closed) { aprsis_status.error=closed;aprsis_status.state=IS_DRIVER_ERROR;break; }
            }
        }
        if (cancelled()) break;
        if (rc==-100) {
            aprsis_status.error=0;aprsis_status.state=IS_WAIT_WLAN;
            if (!pause_for(500)) break;
            continue;
        }
        aprsis_status.error=rc;
        if (rc==-2005 || rc==-13) {
            aprsis_status.state=rc==-13 ? IS_AUTH_ERROR : IS_DRIVER_ERROR;break;
        }
        aprsis_status.state=IS_RETRY;++aprsis_status.reconnects;
        if (!pause_for(backoff)) break;
        if (backoff<60000) { backoff*=2;if (backoff>60000) backoff=60000; }
    }
    is_free(w);active=0;
    if (cancelled() && aprsis_status.state!=IS_DRIVER_ERROR) aprsis_status.state=IS_OFF;
#ifdef APRS_IS_MODULE
    is_finish(&busy);
#else
    __atomic_store_n(&busy,0,__ATOMIC_RELEASE);
#endif
}
int aprsis_start(const struct aprsis_config *config)
{
    if (!aprsis_config_valid(config)) return -22;
    unsigned flags=is_lock();
    if (busy) { is_unlock(flags);return -16; }
    if (!is_network_driver_ready()) {
        aprsis_status.state=IS_WAIT_WLAN;aprsis_status.error=0;is_unlock(flags);return -11;
    }
    busy=1;stopped=0;is_unlock(flags);
    struct work *w=is_alloc(sizeof(*w));
    if (!w) { __atomic_store_n(&busy,0,__ATOMIC_RELEASE);return -12; }
    memset(w,0,sizeof(*w));w->cfg=*config;active=w;
    /* The UI task consumes the ring; reset indices only while that task starts us. */
    written=read_index=0;
    aprsis_status=(struct aprsis_status){.state=IS_STARTING};
    static const uintptr_t task[]={(uintptr_t)aprsis_worker,0xe8,1,4096};
    if (!is_thread(task)) {
        is_free(w);active=0;__atomic_store_n(&busy,0,__ATOMIC_RELEASE);
        aprsis_status.state=IS_OFF;return -11;
    }
    return 0;
}
