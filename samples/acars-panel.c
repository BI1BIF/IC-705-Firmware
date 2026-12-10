/* ACARS receive session and IC-705 panel. No transmitter or PTT entry. */
#include "acars-panel.h"
#include "acars-rx.h"
#include "aprs-direction.h"
#include <math.h>
#include <string.h>
#include "acars-flags.h"
#ifdef ACARS_AIRLINE_PREVIEW
#include "acars-airline-preview.h"
#endif

#ifndef ACARS_GRAPHICS_SHIFT
#define ACARS_GRAPHICS_SHIFT 0
#endif
#define ROM(address) ((address) + ACARS_GRAPHICS_SHIFT)

enum { HOME, RADAR, DETAIL, ALERT };
enum { ROWS=6, CAPACITY=16, PER_FLIGHT=4, TOP=84, FIRST=106, ROW_H=23, FOOT=FIRST+ROWS*ROW_H, LEFT=200 };
enum { DETAIL_NEWER=274, DETAIL_OLDER=327, DETAIL_BACK=407 };
enum { WHITE=15, MUTED=57, POS_TTL=300, KM_X=432, ARROW_X=460 };
enum { RADAR_X=100, RADAR_Y=175, RADAR_R=70, TIME_UNKNOWN=25 };
enum { RANGE_STEP=100, RANGE_MAX=600, RANGE_DEFAULT=200, RANGE_X=8, RANGE_Y=247, RANGE_W=80 };
enum { POP_SHIFT=52, POP_L=2, POP_R=383, POP_T=25, POP_B=269, POP_BACK=283, POP_BACK_Y=222 };

struct Record {
    uint32_t id, flight_id, received_ms;
    uint16_t km, bearing, position_tick, local_minute;
    int32_t altitude;
    float latitude, longitude;
    char reg[8], flight[7], label[3], time[9];
    uint8_t flag, position, range, position_hour;
};
struct Message { struct Record record; char body[6*41+1]; };
struct Session {
    struct AcarsReceiver rx;
    struct Message rows[CAPACITY];
    uint8_t order[CAPACITY];
    unsigned count, serial, selected, detail_id, first, pending;
    uint32_t now, opened, shown, radar_at;
    unsigned page, dirty, range_mask, radar_km;
};
struct Site { float lat, lon; unsigned valid, utc, local; };
struct Snapshot {
    struct Record rows[ROWS], detail;
    char body[sizeof ((struct Message *)0)->body];
    unsigned count, first, total, selected, page, site_valid, newer, older, radar_km;
};

static struct Session *session;
static struct Site site = {.utc=86400,.local=86400};
static unsigned readers, stopping;
const unsigned acars_session_bytes = sizeof(struct Session);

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

unsigned acars_active(void) { return session != 0 && !stopping; }

unsigned acars_start(void)
{
    if (session) return !stopping;
    if (!acars_claim_radio()) return 0;
    struct Session *fresh = acars_alloc(sizeof *fresh);
    if (!fresh) {
        acars_release_radio();
        return 0;
    }
    memset(fresh,0,sizeof *fresh);
    fresh->dirty=1;
    fresh->radar_km=RANGE_DEFAULT;
    unsigned flags=lock();
    session=fresh;
    unlock(flags);
    return 1;
}

static void finish_stop(void)
{
    unsigned flags=lock();
    struct Session *old=stopping && !readers ? session : 0;
    if (old) session=0;
    unlock(flags);
    if (!old) return;
    acars_free(old);
    acars_release_radio();
    stopping=0;
}

#ifdef ACARS_EMBEDDED
unsigned acars_idle(void)
{
    finish_stop();
    return !session && !stopping;
}

unsigned acars_wants_frame(void)
{
    return acars_active() && (session->page!=HOME || session->pending);
}
#endif

void acars_stop(void)
{
    if (!session) return;
    acars_list_chrome(0);
    unsigned flags=lock();
    stopping=1;
    unlock(flags);
    finish_stop();
}

void acars_set_site(float lat, float lon, unsigned valid)
{
    if (valid>2 || !(lat>=-90 && lat<=90 && lon>=-180 && lon<=180)) valid=0;
    unsigned flags=lock();
    if (session && (site.valid!=valid || site.lat!=lat || site.lon!=lon)) session->dirty=1;
    site.lat=lat;
    site.lon=lon;
    site.valid=valid;
    unlock(flags);
}

void acars_set_clock(unsigned utc_seconds, unsigned local_seconds)
{
    unsigned flags=lock();
    site.utc=utc_seconds;
    site.local=local_seconds;
    unlock(flags);
}

static unsigned alnum(unsigned c)
{
    return (c>='0' && c<='9') || (c>='A' && c<='Z');
}

static void identifier(char *out, const uint8_t *s, unsigned n, unsigned hyphen)
{
    while (n && (*s=='.' || *s==' ')) { ++s; --n; }
    while (n && (s[n-1]=='.' || s[n-1]==' ')) --n;
    for (unsigned i=0;i<n;++i)
        if (!alnum(s[i]) && !(hyphen && i && i+1<n && s[i]=='-')) return;
    memcpy(out,s,n);
}

enum { CN=1, US, JP, FR, GB, NL, NO, SG, DE, KR, AU };
static unsigned registry_flag(const char *s)
{
    const struct { const char *mark; uint8_t length, flag; } marks[] = {
        {"B-",2,CN},{"N",1,US},{"JA",2,JP},{"F-",2,FR},{"G-",2,GB},{"PH-",3,NL},
        {"LN-",3,NO},{"9V-",3,SG},{"D-",2,DE},{"HL",2,KR},{"VH-",3,AU}
    };
    if (s[0]=='N' && (s[1]<'1' || s[1]>'9')) return 0;
    for (unsigned i=0;i<sizeof marks/sizeof *marks;++i)
        if (s[marks[i].length] && !strncmp(s,marks[i].mark,marks[i].length)) return marks[i].flag;
    return 0;
}

static unsigned hex(unsigned c)
{
    if (c>='0' && c<='9') return c-'0';
    c&=~32u;
    return c>='A' && c<='F' ? c-'A'+10 : 16;
}

static uint16_t crc_next(uint16_t crc, unsigned byte)
{
    crc^=byte<<8;
    for (unsigned i=0;i<8;++i) crc=(crc<<1)^((crc&0x8000)?0x1021:0);
    return crc;
}

static int signed_bits(unsigned value, unsigned bits)
{
    const unsigned sign=1u<<(bits-1);
    return (int)((value&((sign<<1)-1))^sign)-(int)sign;
}

static int decimal(const uint8_t *s,unsigned n)
{
    int value=0;
    for (unsigned i=0;i<n;++i) {
        unsigned digit=(unsigned)(s[i]-'0');
        if (digit>9) return -1;
        value=value*10+(int)digit;
    }
    return value;
}

static unsigned coordinate(const uint8_t *s,unsigned degree_digits,char positive,char negative,float *result)
{
    int d=decimal(s+1,degree_digits),m=decimal(s+1+degree_digits,2);
    int fraction=decimal(s+degree_digits+4,1),limit=degree_digits==2?90:180;
    if ((s[0]!=positive && s[0]!=negative) || s[degree_digits+3]!='.' ||
        d<0 || d>limit || m<0 || m>=60 || fraction<0 || (d==limit && (m || fraction))) return 0;
    *result=(d+(m*10+fraction)/600.f)*(s[0]==positive?1.f:-1.f);
    return 1;
}

static void off_position(struct Record *r,const uint8_t *text,unsigned n)
{
    /* ACARS QQ OFF report, in the fixed position-bearing variant. */
    if (n<40 || memcmp(text+12,"001FE",5)) return;
    int day=decimal(text+17,2),h=decimal(text+19,2),m=decimal(text+21,2),s=decimal(text+23,2);
    if (day<1 || day>31 || h<0 || h>23 || m<0 || m>59 || s<0 || s>59) return;
    if (!coordinate(text+25,2,'N','S',&r->latitude) ||
        !coordinate(text+32,3,'E','W',&r->longitude) || (!r->latitude && !r->longitude)) return;
    r->altitude=INT32_MIN;
    r->position_hour=h;
    r->position_tick=(m*60+s)*8;
    r->position=1;
}

static unsigned position_space(unsigned c)
{
    return c==' ' || c=='\t' || c=='\r' || c=='\n';
}

static const uint8_t *position_field(const uint8_t *text,unsigned n,const char *key,unsigned *size)
{
    unsigned length=strlen(key);
    for (unsigned start=0;start<n;) {
        unsigned end=start;
        while (end<n && text[end]!=',') ++end;
        unsigned next=end+1;
        while (start<end && position_space(text[start])) ++start;
        while (end>start && position_space(text[end-1])) --end;
        if (end-start>length && !memcmp(text+start,key,length)) {
            start+=length;
            while (start<end && position_space(text[start])) ++start;
            *size=end-start;
            return text+start;
        }
        start=next;
    }
    *size=0;
    return text;
}

static unsigned decimal_degrees(const uint8_t *s,unsigned n,unsigned limit,char positive,char negative,float *value)
{
    if (n<6 || (s[0]!=positive && s[0]!=negative)) return 0;
    unsigned start=1;
    while (start<n && position_space(s[start])) ++start;
    unsigned dot=start;
    while (dot<n && s[dot]!='.') ++dot;
    if (dot==start || dot-start>3 || n-dot!=4) return 0;
    int degrees=decimal(s+start,dot-start), milli=decimal(s+dot+1,3);
    if (degrees<0 || (unsigned)degrees>limit || milli<0 ||
        ((unsigned)degrees==limit && milli)) return 0;
    *value=(degrees+milli*.001f)*(s[0]==positive?1.f:-1.f);
    return 1;
}

static void present_position(struct Record *r,const uint8_t *text,unsigned n)
{
    /* Label 11 varies in its opening text and spacing. Use the named fields. */
    unsigned size;
    const uint8_t *field=position_field(text,n,"LAT ",&size);
    if (!decimal_degrees(field,size,90,'N','S',&r->latitude)) return;
    field=position_field(text,n,"LON ",&size);
    if (!decimal_degrees(field,size,180,'E','W',&r->longitude)) return;
    if (!r->latitude && !r->longitude) return;
    r->position=1;
    r->position_hour=TIME_UNKNOWN;
    field=position_field(text,n,"ALT ",&size);
    int altitude=size && size<=5 ? decimal(field,size) : -1;
    r->altitude=altitude<0 ? INT32_MIN : altitude;
    field=position_field(text,n,"UTC ",&size);
    if (size!=6) return;
    int h=decimal(field,2),m=decimal(field+2,2),s=decimal(field+4,2);
    if (h<0 || h>23 || m<0 || m>59 || s<0 || s>59) return;
    r->position_hour=h;
    r->position_tick=(m*60+s)*8;
}

static void position(struct Record *r, const uint8_t *text, unsigned n)
{
    if (!strcmp(r->label,"QQ")) { off_position(r,text,n); return; }
    static const char *const labels[]={"H1","A6","AA","B6","BA"};
    unsigned label=0;
    while (label<sizeof labels/sizeof *labels && strcmp(r->label,labels[label])) ++label;
    if (label==sizeof labels/sizeof *labels) return;
    if (label==0 && n>=4 && text[0]=='#' && text[3]=='B') {
        text+=4; n-=4;
        if (n>=4 && text[0]=='/' && text[3]==' ') { text+=4; n-=4; }
    }
    if (n && *text=='/') { ++text; --n; }
    unsigned prefix=0;
    while (prefix<n && alnum(text[prefix])) ++prefix;
    if ((prefix!=4 && prefix!=7) || n<prefix+37 || memcmp(text+prefix,".ADS",4)) return;
    const uint8_t *encoded=text+prefix+1;
    char name[8]={0};
    identifier(name,encoded+3,7,1);
    if (!r->reg[0] || strcmp(name,r->reg)) return;
    unsigned bytes=n-prefix-11;
    if (bytes&1) return;
    uint16_t crc=0xffff;
    for (unsigned i=0;i<10;++i) crc=crc_next(crc,encoded[i]);
    uint8_t report[11];
    for (unsigned i=0;i<bytes/2;++i) {
        unsigned hi=hex(encoded[10+i*2]),lo=hex(encoded[11+i*2]);
        if (hi>15 || lo>15) return;
        unsigned byte=hi*16+lo;
        crc=crc_next(crc,byte);
        if (i<sizeof report) report[i]=byte;
    }
    if (crc!=0x1d0f || (report[0]!=7 && report[0]!=9 && report[0]!=10 &&
        report[0]!=18 && report[0]!=19 && report[0]!=20)) return;
    const uint8_t *p=report+1;
    unsigned lat=(p[0]<<13)|(p[1]<<5)|(p[2]>>3);
    unsigned lon=((p[2]&7)<<18)|(p[3]<<10)|(p[4]<<2)|(p[5]>>6);
    unsigned alt=((p[5]&63)<<10)|(p[6]<<2)|(p[7]>>6);
    unsigned when=((p[7]&63)<<9)|(p[8]<<1)|(p[9]>>7);
    float latitude=signed_bits(lat,21)*(180.0f/1048576), longitude=signed_bits(lon,21)*(180.0f/1048576);
    if (!(p[9]&14) || when>=28800 || latitude < -90 || latitude > 90) return;
    r->latitude=latitude; r->longitude=longitude;
    r->altitude=signed_bits(alt,16)*4;
    r->position=1;
    r->position_tick=when;
    r->position_hour=24;
}

static unsigned fresh(const struct Record *r,const struct Site *s,unsigned now)
{
    if (!r->position || r->position_hour==TIME_UNKNOWN || s->utc>=86400 ||
        (now-r->received_ms)/1000>POS_TTL) return 0;
    unsigned period=r->position_hour<24 ? 691200 : 28800;
    unsigned stamp=(s->utc*8)%period;
    unsigned position=r->position_tick+(r->position_hour<24 ? r->position_hour*28800u : 0);
    /* A one-second lead covers sampling the receiver clock once per second. */
    unsigned age=(stamp+period-position)%period;
    return age<=POS_TTL*8 || age>=period-8;
}

static void project(struct Record *r,const struct Record *position,const struct Site *s)
{
    const float rad=.0174532925199433f;
    float a=s->lat*rad, b=position->latitude*rad, d=(position->longitude-s->lon)*rad;
    float east=sinf(d)*cosf(b), north=cosf(a)*sinf(b)-sinf(a)*cosf(b)*cosf(d);
    float cross=sqrtf(east*east+north*north), dot=sinf(a)*sinf(b)+cosf(a)*cosf(b)*cosf(d);
    r->bearing=360;
    if (cross>1e-7f) {
        float heading=atan2f(east,north)/rad;
        r->bearing=(unsigned)(heading+360.5f)%360;
    }
    r->km=(unsigned)(6371.0088f*atan2f(cross,dot)+.5f);
    r->range=1;
}

static void time_text(char out[9], unsigned t)
{
    if (t>=86400) { memcpy(out,"--:--:--",9); return; }
    unsigned fields[3]={t/3600,t/60%60,t%60};
    for (unsigned i=0;i<3;++i) {
        out[3*i]='0'+fields[i]/10;
        out[3*i+1]='0'+fields[i]%10;
        out[3*i+2]=i==2?0:':';
    }
}

static const struct Record *at(const struct Session *s,unsigned index)
{
    return &s->rows[s->order[index]].record;
}

static unsigned same_flight(const struct Record *a,const struct Record *b)
{
    if (a->reg[0] && b->reg[0])
        return !strcmp(a->reg,b->reg) &&
            (!a->flight[0] || !b->flight[0] || !strcmp(a->flight,b->flight));
    return a->flight[0] && !strcmp(a->flight,b->flight);
}

static unsigned flights(const struct Session *s,uint8_t list[CAPACITY])
{
    unsigned count=0;
    for (unsigned i=0;i<s->count;++i) {
        unsigned j=0;
        while (j<count && at(s,list[j])->flight_id!=at(s,i)->flight_id) ++j;
        if (j==count) list[count++]=i;
    }
    return count;
}

static void remember(struct Session *s,struct Message *message)
{
    struct Record *r=&message->record;
    unsigned previous=0, last=0, copies=0, last_plain=0, kept_position=0;
    for (unsigned i=0;i<s->count;++i) {
        const struct Record *old=at(s,i);
        if (!previous && same_flight(r,old)) {
            previous=old->flight_id;
            if (!r->flight[0]) memcpy(r->flight,old->flight,sizeof r->flight);
            if (!r->reg[0]) {
                memcpy(r->reg,old->reg,sizeof r->reg);
                r->flag=old->flag;
            }
        }
        if (previous && old->flight_id==previous) {
            last=i;
            if (!old->position || old->position_hour==TIME_UNKNOWN) last_plain=i+1;
            else if (r->received_ms-old->received_ms<=POS_TTL*1000) kept_position=1;
            ++copies;
        }
    }
    unsigned slot=0;
    if (copies==PER_FLIGHT || s->count==CAPACITY) {
        unsigned remove=s->count-1;
        if (copies==PER_FLIGHT)
            remove=kept_position && (!r->position || r->position_hour==TIME_UNKNOWN) && last_plain ? last_plain-1 : last;
        if (copies!=PER_FLIGHT) {
            uint8_t latest[CAPACITY];
            unsigned count=flights(s,latest);
            /* Prefer old history over the only row for another flight. */
            if (count<s->count) {
                while (count && latest[count-1]==remove) { --count; --remove; }
            } else if (previous && !kept_position) remove=last;
        }
        slot=s->order[remove];
        --s->count;
        memmove(s->order+remove,s->order+remove+1,s->count-remove);
    } else {
        unsigned used=0;
        for (unsigned i=0;i<s->count;++i) used|=1u<<s->order[i];
        while (used&(1u<<slot)) ++slot;
    }
    r->id=++s->serial;
    r->flight_id=previous ? previous : r->id;
    s->rows[slot]=*message;
    memmove(s->order+1,s->order,s->count++);
    s->order[0]=slot;
    if (!previous && s->page==HOME && !s->pending) s->pending=r->id;
    s->dirty=1;
}

static void packet(void *arg, const struct AcarsFrame *frame)
{
    struct Session *s=arg;
    const uint8_t *b=frame->bytes;
    unsigned n=frame->length;
    struct Message msg={0};
    struct Record *r=&msg.record;
    unsigned flags=lock();
    struct Site here=site;
    r->received_ms=s->now;
    unlock(flags);
    time_text(r->time,here.utc);
    r->local_minute=here.local/60;
    r->label[0]=b[9]; r->label[1]=b[10];
    if (b[9]=='_' && b[10]==0x7f) return;
    unsigned start=13;
    if (b[11]>='0' && b[11]<='9') {
        identifier(r->reg,b+1,7,1);
        r->flag=registry_flag(r->reg);
        if (n>=24 && b[12]==2 && alnum(b[13]) && alnum(b[14]) && alnum(b[15]) && b[16]>='A' && b[16]<='Z') {
            identifier(r->flight,b+17,6,0);
            if (!strcmp(r->flight,"000000")) r->flight[0]=0;
            start=23;
            if (strcmp(r->label,"11") && b[16]=='A' && b[n-1]==3)
                position(r,b+start,n-start-1);
        }
    }
    if (!r->reg[0] && !r->flight[0]) return;
    for (unsigned i=0;i<sizeof msg.body-1 && start+i+1<n;++i) {
        unsigned c=b[start+i];
        msg.body[i]=c>=32 && c<=126 ? c : ' ';
    }
    if (start==23 && !strcmp(r->label,"11"))
        present_position(r,(const uint8_t *)msg.body,strlen(msg.body));
    flags=lock();
    remember(s,&msg);
    unlock(flags);
}

void acars_feed(const int16_t *pcm, unsigned count, uint32_t now_ms)
{
    unsigned flags=lock();
    struct Session *s=stopping ? 0 : session;
    if (s) { s->now=now_ms; ++readers; }
    unlock(flags);
    if (!s) return;
    acars_receive(&s->rx,pcm,count,packet,s);
    flags=lock();
    --readers;
    unlock(flags);
}

unsigned acars_open_list(void)
{
    if (!acars_active()) return 0;
    acars_list_chrome(1);
    unsigned flags=lock();
    session->page=RADAR;
    session->first=0;
    session->pending=0;
    session->dirty=1;
    unlock(flags);
    return 1;
}

unsigned acars_exit(void)
{
    if (!acars_active() || session->page==HOME) return 0;
    if (session->page==RADAR) acars_list_chrome(0);
    unsigned flags=lock();
    session->page=session->page==DETAIL?RADAR:HOME;
    session->pending=0;
    session->dirty=1;
    unlock(flags);
    return 1;
}

static const struct Record *message(const struct Session *s,int step)
{
    const struct Record *latest=0,*newer=0;
    unsigned found=0;
    for (unsigned i=0;i<s->count;++i) {
        const struct Record *row=at(s,i);
        if (row->flight_id!=s->selected) continue;
        if (!latest) latest=row;
        if (found) return row;
        if (row->id==s->detail_id) {
            if (step==0) return row;
            if (step<0) return newer;
            found=1;
        }
        newer=row;
    }
    return step==0 ? latest : 0;
}

unsigned acars_touch(unsigned x, unsigned y)
{
    if (!acars_active() || session->page==HOME || x>=480 || y>=272) return 0;
    struct Session *s=session;
    if (s->page==ALERT) {
        if (x<POP_SHIFT+POP_L || x>POP_SHIFT+POP_R || y<POP_T || y>POP_B) return 0;
        if (x>=POP_SHIFT+POP_BACK && x<POP_SHIFT+POP_BACK+80 && y>=POP_BACK_Y && y<POP_BACK_Y+43) acars_exit();
        return 1;
    }
    if (y<TOP) return 0;
    unsigned flags=lock();
    if (s->page==RADAR) {
        if (x>=RANGE_X && x<RANGE_X+RANGE_W && y>=RANGE_Y && y<RANGE_Y+22) {
            s->radar_km=s->radar_km==RANGE_MAX?RANGE_STEP:s->radar_km+RANGE_STEP;
        } else {
            uint8_t list[CAPACITY];
            unsigned count=flights(s,list);
            if (s->first>=count) s->first=0;
            if (x>=LEFT && y>=FIRST && y<FOOT) {
                unsigned row=s->first+(y-FIRST)/ROW_H;
                if (row<count) s->selected=at(s,list[row])->flight_id;
            } else if (y>=FOOT && x>=423 && count) {
                s->detail_id=0;
                if (!message(s,0)) s->selected=at(s,list[s->first])->flight_id;
                s->detail_id=message(s,0)->id;
                s->page=DETAIL;
            } else if (y>=FOOT && x>=344 && x<384 && s->first) {
                s->first=s->first>ROWS ? s->first-ROWS : 0;
            } else if (y>=FOOT && x>=384 && x<423 && s->first+ROWS<count) {
                s->first+=ROWS;
            }
        }
    } else if (y>=FOOT) {
        if (x>=DETAIL_BACK) s->page=RADAR;
        else if (x>=DETAIL_NEWER && x<DETAIL_OLDER+53) {
            const struct Record *next=message(s,x<DETAIL_OLDER?-1:1);
            if (next) s->detail_id=next->id;
        }
    }
    s->dirty=1;
    unlock(flags);
    return 1;
}

typedef unsigned (*Select)(unsigned,unsigned);
typedef void (*Blit)(const uint16_t *,int,unsigned,int,int,int,int);
struct Paint { unsigned off, display; float clear[4]; };
static const float base[]={.032f,.054f,.069f,1}, bar[]={.10f,.22f,.27f,1};
static const float hilite[]={.13f,.31f,.37f,1}, rule[]={.18f,.28f,.33f,1};
static const float outline[]={.44f,.65f,.69f,1}, key[]={.20f,.27f,.30f,1};
static const float gold[]={.98f,.79f,.25f,1};
/* The main target shares storage with the native waterfall. Fold the right
   edge into three tiles in the spare top rows of the independent modal target. */
enum { PANEL_SPLIT=374, PANEL_TILE=480-PANEL_SPLIT, PANEL_TILE_2=152, PANEL_TILE_3=221 };
static unsigned layer, folded;

static unsigned begin(struct Paint *p,unsigned target)
{
    p->off=((unsigned (*)(void))ROM(0x20195188))();
    p->display=((unsigned (*)(void))ROM(0x20194c10))();
    if (!((Select)ROM(0x201951ac))(p->off,target)) return 0;
    layer=target;
    folded=0;
    ((void (*)(unsigned,unsigned,float *))ROM(0x202632a1))(0x1121,4,p->clear);
    return 1;
}

static int tile_end(int y)
{
    return y<PANEL_TILE_2 ? PANEL_TILE_2 : y<PANEL_TILE_3 ? PANEL_TILE_3 : 272;
}

static void fold(int *x,int *y)
{
    if (!folded || *x<PANEL_SPLIT) return;
    int tile=*y<PANEL_TILE_2 ? 0 : *y<PANEL_TILE_3 ? 1 : 2;
    *x+=tile*PANEL_TILE-PANEL_SPLIT;
    *y-=tile==0 ? TOP : tile==1 ? PANEL_TILE_2 : PANEL_TILE_3;
}

static void fill(const float rgba[4],int x,int y,int width,int height)
{
    ((void (*)(unsigned,unsigned,const float *))ROM(0x202631f3))(0x1121,4,rgba);
    void (*rect)(int,int,int,int)=(void *)ROM(0x2026362f);
    int right=x+width, bottom=y+height;
    if (!folded || right<=PANEL_SPLIT) { rect(x,272-bottom,width,height); return; }
    if (x<PANEL_SPLIT) {
        rect(x,272-bottom,PANEL_SPLIT-x,height);
        x=PANEL_SPLIT;
    }
    while (y<bottom) {
        int end=tile_end(y);
        if (end>bottom) end=bottom;
        int dx=x,dy=y;
        fold(&dx,&dy);
        rect(dx,272-dy-(end-y),right-x,end-y);
        y=end;
    }
}

static void label_span(const char *s,unsigned n,unsigned x,unsigned y,unsigned size,unsigned color,unsigned align)
{
    typedef void (*Painter)(unsigned,unsigned,const char *,unsigned,unsigned,unsigned,unsigned,const uint16_t *,unsigned,unsigned);
    int sx=x,sy=y;
    fold(&sx,&sy);
    const uint16_t point[2]={sx,sy};
    if (n) ((Painter)ROM(0x20142698))(layer,layer==7 && !folded?1518:0,s,n,1,size,color,point,align,0);
}

static void label(const char *s,unsigned x,unsigned y,unsigned size,unsigned color,unsigned align)
{
    label_span(s,strlen(s),x,y,size,color,align);
}

static void text(const char *s, unsigned x, unsigned y) { label(s,x,y+10,12,WHITE,0); }

static void copy_piece(int x,int y,int w,int h)
{
    unsigned pitch=layer==7?384:480, offset=layer==7 && !folded?POP_SHIFT:0;
    int sx=x,sy=y;
    fold(&sx,&sy);
    const uint16_t *target=*(const uint16_t **)((unsigned (*)(unsigned))ROM(0x20195190))(layer);
    ((Blit)ROM(0x20263b13))(target+(sy+h-1)*pitch+sx,-2*(int)pitch,3,x+offset,272-y-h,w,h);
}

static void copy_panel_box(int left,int top,int right,int bottom)
{
    if (right<=left || bottom<=top) return;
    if (left<PANEL_SPLIT) {
        int end=right<PANEL_SPLIT?right:PANEL_SPLIT;
        copy_piece(left,top,end-left,bottom-top);
        left=end;
    }
    while (left<right && top<bottom) {
        int end=tile_end(top);
        if (end>bottom) end=bottom;
        copy_piece(left,top,right-left,end-top);
        top=end;
    }
}

static void copy_panel(unsigned controls)
{
    int right=controls&ACARS_MULTI?ACARS_MULTI_LEFT:480;
    int af_top=controls&ACARS_AF_MENU?ACARS_AF_MENU_TOP:
               controls&ACARS_AF_LEVEL?ACARS_AF_LEVEL_TOP:272;
    int left=af_top<272?ACARS_AF_RIGHT:0;
    if (left) copy_panel_box(0,TOP,left,af_top);
    if (controls&ACARS_TWIN) {
        copy_panel_box(left,TOP,right,ACARS_TWIN_TOP);
        copy_panel_box(left,ACARS_TWIN_TOP,ACARS_TWIN_LEFT,ACARS_TWIN_BOTTOM);
        copy_panel_box(ACARS_TWIN_RIGHT,ACARS_TWIN_TOP,right,ACARS_TWIN_BOTTOM);
        copy_panel_box(left,ACARS_TWIN_BOTTOM,right,272);
    } else copy_panel_box(left,TOP,right,272);
}

static void finish(struct Paint *p,int x,int y,int w,int h,unsigned edges_only,unsigned controls)
{
    ((void (*)(unsigned,unsigned,const float *))ROM(0x202631f3))(0x1121,4,p->clear);
    ((void (*)(void))ROM(0x20263191))();
    if (((Select)ROM(0x20194c18))(p->display,*(volatile uint8_t *)0x20380cbc)) {
        if (folded) copy_panel(controls);
        else if (edges_only) {
            copy_piece(x,y,w,1); copy_piece(x,y+h-1,w,1);
            copy_piece(x,y+1,1,h-2); copy_piece(x+w-1,y+1,1,h-2);
        } else copy_piece(x,y,w,h);
        ((void (*)(void))ROM(0x20263191))();
    }
    ((Select)ROM(0x201951ac))(p->off,18);
}

void acars_status(unsigned x)
{
    /* White airplane silhouette, pointing 45 degrees to the upper right. */
    static const uint8_t plane[][3]={
        {10,0,2},{9,1,3},{1,2,4},{8,2,3},{2,3,8},{4,4,5},{5,5,4},
        {4,6,5},{0,7,6},{7,7,3},{2,8,3},{8,8,2},{3,9,2},{8,9,2},
        {4,10,1},{9,10,1},
    };
    static const float white[]={1,1,1,1};
    const unsigned strips=sizeof plane/sizeof *plane;
    struct Paint p;
    if (!begin(&p,18)) return;
    for (unsigned i=0;i<strips;++i)
        fill(white,x+1+plane[i][0],4+plane[i][1],plane[i][2],1);
    ((void (*)(unsigned,unsigned,const float *))ROM(0x202631f3))(0x1121,4,p.clear);
    ((void (*)(void))ROM(0x20263191))();
    if (((Select)ROM(0x20194c18))(p.display,*(volatile uint8_t *)0x20380cbc)) {
        for (unsigned i=0;i<strips;++i)
            copy_piece(x+1+plane[i][0],4+plane[i][1],plane[i][2],1);
        ((void (*)(void))ROM(0x20263191))();
    }
    ((Select)ROM(0x201951ac))(p.off,18);
}

static void digits(char out[12], int value)
{
    char back[10];
    unsigned n=0, v=value<0?-(unsigned)value:(unsigned)value;
    if (value<0) *out++='-';
    do { back[n++]='0'+v%10; v/=10; } while (v);
    while (n) *out++=back[--n];
    *out=0;
}

static void coordinate_text(char out[12],float value)
{
    int scaled=(int)(value*10000.f+(value<0?-.5f:.5f));
    unsigned magnitude=scaled<0 ? -scaled : scaled;
    char *number=out;
    if (scaled<0) *number++='-';
    digits(number,magnitude/10000);
    char *fraction=number+strlen(number);
    *fraction++='.';
    for (unsigned place=1000;place;place/=10) *fraction++='0'+magnitude/place%10;
    *fraction=0;
}

static void blit_pixels(const uint16_t *pixels,int x,int y,int width,int height)
{
    uintptr_t end=(uintptr_t)pixels+2*width*height;
    for (uintptr_t at=(uintptr_t)pixels&~(uintptr_t)31;at<end;at+=32)
        __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" :: "r"(at) : "memory");
    __asm__ volatile("dsb sy" ::: "memory");
    fold(&x,&y);
    ((Blit)ROM(0x20263b13))(pixels+(height-1)*width,-2*width,3,x,272-y-height,width,height);
}

static void flag(unsigned kind, int x, int y)
{
    if (!kind) return;
    uint16_t pixels[12*16];
    const struct FlagTile *tile=acars_flags+kind-1;
    for (unsigned i=0;i<sizeof tile->indices;++i) {
        pixels[i*2]=tile->palette[tile->indices[i]&15];
        pixels[i*2+1]=tile->palette[tile->indices[i]>>4];
    }
    blit_pixels(pixels,x,y,16,12);
}

static void airline(const char *flight,int x,int y)
{
    unsigned a=(unsigned)(flight[0]-'0'),b=(unsigned)(flight[1]-'0');
    if (!alnum(flight[0]) || !alnum(flight[1]) || (a<10 && b<10)) return;
    unsigned count=(unsigned)(flight[2]-'0')<10 ? 2 : 3;
    if ((unsigned)(flight[count]-'0')>=10 || (count==3 &&
        !(flight[0]>='A' && flight[1]>='A' && flight[2]>='A' && flight[2]<='Z'))) return;
#ifdef ACARS_AIRLINE_PREVIEW
    for (unsigned i=0;i<sizeof acars_airline_tiles/sizeof *acars_airline_tiles;++i) {
        const struct AirlineTile *tile=&acars_airline_tiles[i];
        if (count!=2 || memcmp(flight,tile->code,2)) continue;
        uint16_t pixels[12*12];
        for (unsigned j=0;j<sizeof tile->indices;++j) {
            pixels[2*j]=tile->palette[tile->indices[j]&15];
            pixels[2*j+1]=tile->palette[tile->indices[j]>>4];
        }
        blit_pixels(pixels,x+3,y+1,12,12);
        return;
    }
#endif
    char code[4]={0};
    memcpy(code,flight,count);
    fill(bar,x-3,y-1,25,15);
    label(code,x+9,y+10,9,WHITE,1);
}

static int projected_x(unsigned bearing, unsigned scale)
{
    return (int)(sinf((float)bearing*.01745329252f)*(float)scale);
}

static int projected_y(unsigned bearing, unsigned scale)
{
    return -(int)(cosf((float)bearing*.01745329252f)*(float)scale);
}

static void arrow(unsigned bearing, int x, int y)
{
    enum { SIZE=APRS_DIRECTION_SIZE };
    uint16_t pixels[SIZE*SIZE];
    aprs_direction_pixels(pixels,1+((bearing+22)/45)%8,0);
    /* Only write the ink. The original APRS marker can sit on a selected row. */
    for (int row=0;row<SIZE;++row) {
        const uint16_t *line=pixels+row*SIZE;
        for (int col=0;col<SIZE;) {
            if (!line[col]) { ++col; continue; }
            const int first=col++;
            while (col<SIZE && line[col]) ++col;
            blit_pixels(line+first,x+first,y+row,col-first,1);
        }
    }
}

static void button(const char *word,int x,int y,int width)
{
    fill(outline,x,y,width,22); fill(key,x+1,y+1,width-2,20);
    label(word,x+width/2,y+14,12,WHITE,1);
}

static void history(const struct Snapshot *v)
{
    fill(base,LEFT,TOP,480-LEFT,272-TOP);
    fill(bar,LEFT,TOP,480-LEFT,FIRST-TOP);
    text("AIRCRAFT",208,TOP+3); text("FLIGHT",301,TOP+3); text("TIME",379,TOP+3); text("km",KM_X,TOP+3);
    const struct Record *r=0;
    for (unsigned i=0;i<ROWS;++i) {
        int y=FIRST+i*ROW_H;
        fill(rule,LEFT,y+ROW_H-1,480-LEFT,1);
        if (i>=v->count) continue;
        const struct Record *item=v->rows+i;
        if (item->flight_id==v->selected) { fill(hilite,LEFT,y,480-LEFT,ROW_H-1); r=item; }
        flag(item->flag,207,y+4);
        text(item->reg[0]?item->reg:"--",228,y+3);
        airline(item->flight,297,y+3);
        text(item->flight[0]?item->flight:"--",317,y+3);
        char time[9];
        time_text(time,item->local_minute*60u);
        time[5]=0;
        text(time,379,y+3);
        char km[12]="--";
        if (item->range) {
            digits(km,item->km);
            if (item->bearing<360) arrow(item->bearing,ARROW_X,y+2);
        }
        text(km,KM_X,y+3);
    }
    if (!v->count) text("No ACARS packets",212,FIRST+5);
    if (r) { text(r->time,209,251); text(r->label,276,251); }
    if (v->first) button("<",350,247,31);
    if (v->first+ROWS<v->total) button(">",388,247,31);
    if (v->count) button("DETAIL",422,247,56);
}

struct Mark { int x,y; unsigned selected; const char *label; };
static unsigned radar_marks(const struct Snapshot *v,struct Mark *marks)
{
    if (!v->site_valid) return 0;
    unsigned count=0;
    for (unsigned i=0;i<v->count;++i) {
        const struct Record *p=v->rows+i;
        if (!p->range || p->bearing>=360 || p->km>v->radar_km) continue;
        unsigned duplicate=0;
        for (unsigned j=0;j<i;++j)
            if (p->reg[0] && v->rows[j].range && !strcmp(p->reg,v->rows[j].reg)) { duplicate=1; break; }
        if (duplicate && p->flight_id!=v->selected) continue;
        unsigned radius=p->km*RADAR_R/v->radar_km;
        marks[count++]=(struct Mark){RADAR_X+projected_x(p->bearing,radius),RADAR_Y+projected_y(p->bearing,radius),
                                    p->flight_id==v->selected,p->flight};
    }
    return count;
}

struct Box { int x0,y0,x1,y1; };
static void mark_labels(const struct Mark *marks,unsigned count)
{
    struct Box occupied[2*ROWS+5]={{94,88,107,104},{94,248,107,264},{10,165,26,180},
                                   {172,165,190,180},{RANGE_X,RANGE_Y,RANGE_X+RANGE_W,RANGE_Y+22}};
    unsigned used=5;
    for (unsigned i=0;i<count;++i) {
        int x=marks[i].x, y=marks[i].y;
        occupied[used++]=(struct Box){x-6,y-6,x+7,y+7};
    }
    for (unsigned pass=0;pass<2;++pass) for (unsigned i=0;i<count;++i) {
        const struct Mark *m=marks+i;
        if (m->selected!=!pass || !*m->label) continue;
        const int w=7*strlen(m->label);
        const int x[]={m->x+8,m->x-w-8,m->x-w/2,m->x-w/2};
        const int y[]={m->y-6,m->y-6,m->y-20,m->y+8};
        for (unsigned j=0;j<4;++j) {
            struct Box b={x[j]-1,y[j]-1,x[j]+w+1,y[j]+13};
            if (b.x0<2 || b.x1>=LEFT-2 || b.y0<TOP+2 || b.y1>=271) continue;
            unsigned k=0;
            for (;k<used;++k) {
                const struct Box *o=occupied+k;
                if (b.x0<o->x1 && o->x0<b.x1 && b.y0<o->y1 && o->y0<b.y1) break;
            }
            if (k!=used) continue;
            occupied[used++]=b;
            if (m->selected) fill(hilite,b.x0,b.y0,b.x1-b.x0,b.y1-b.y0);
            text(m->label,x[j],y[j]);
            break;
        }
    }
}

static void radar(const struct Snapshot *v,unsigned now)
{
    static const uint16_t shades[]={0x08a3,0x1124,0x1965,0x1986,0x21e8};
    enum { R2=RADAR_R*RADAR_R, INNER=RADAR_R/2, INNER2=INNER*INNER };
    int vx[5],vy[5];
    const unsigned sweep=now/20%360, angles[]={22,16,10,5,0};
    for (unsigned i=0;i<5;++i) {
        unsigned b=(sweep+360-angles[i])%360;
        vx[i]=projected_x(b,1024); vy[i]=projected_y(b,1024);
    }
    for (int y=TOP;y<272;++y) {
        uint16_t line[LEFT];
        int dy=y-RADAR_Y;
        for (int x=0;x<LEFT;++x) {
            int dx=x-RADAR_X, rr=dx*dx+dy*dy;
            uint16_t pixel=shades[0];
            if (rr<=R2+RADAR_R) {
                if (v->site_valid && vx[0]*dy>=vy[0]*dx && vx[4]*dy<=vy[4]*dx) {
                    unsigned i=1;
                    while (i<4 && vx[i]*dy>vy[i]*dx) ++i;
                    pixel=shades[i];
                    int ray=vx[4]*dy-vy[4]*dx;
                    if (ray>=-600) pixel=0x4ed5;
                }
                if ((!dx || !dy || (rr>=INNER2-INNER && rr<=INNER2+INNER) ||
                     rr>=R2-RADAR_R) && pixel<0x29c8) pixel=0x29c8;
            }
            if (rr<=5) pixel=0xd71e;
            line[x]=pixel;
        }
        ((Blit)ROM(0x20263b13))(line,LEFT*2,3,0,271-y,LEFT,1);
    }
    text("N",96,88); text("W",14,170); text("E",175,170); text("S",96,249);
    char scale[]="000 km";
    scale[0]='0'+v->radar_km/RANGE_STEP;
    button(scale,RANGE_X,RANGE_Y,RANGE_W);
    if (!v->site_valid) text("No GPS fix",8,90);
    struct Mark marks[ROWS];
    unsigned count=radar_marks(v,marks);
    for (unsigned i=0;i<count;++i) {
        const struct Mark *m=marks+i;
        fill(m->selected?gold:outline,m->x-2,m->y-2,5,5);
    }
    mark_labels(marks,count);
}

static void report(const struct Snapshot *v)
{
    const struct Record *r=&v->detail;
    const int x=14, y=TOP+4, w=452, h=182;
    fill(base,0,TOP,480,272-TOP);
    fill(outline,x,y,w,h); fill(base,x+1,y+1,w-2,h-2);
    fill(bar,x+2,y+2,w-4,19);
    text("ACARS MESSAGE",x+10,y+6);
    flag(r->flag,x+10,y+27);
    text(r->reg[0]?r->reg:"--",x+34,y+25);
    text(r->flight[0]?r->flight:"--",x+112,y+25);
    if (r->range) {
        char km[12]; digits(km,r->km);
        text(km,x+193,y+25); text("km",x+230,y+25);
        if (r->bearing<360) arrow(r->bearing,x+254,y+23);
    } else text(r->position_hour==TIME_UNKNOWN?"POSITION TIME UNKNOWN":
                r->position?"POS UNAVAILABLE":"NO POSITION DATA",x+193,y+25);
    text(r->time,x+10,y+40); text("UTC",x+74,y+40); text(r->label,x+113,y+40);
    if (r->position) {
        char value[12];
        text("LAT",x+10,y+53); coordinate_text(value,r->latitude); text(value,x+45,y+53);
        text("LON",x+121,y+53); coordinate_text(value,r->longitude); text(value,x+156,y+53);
        if (r->altitude!=INT32_MIN) {
            digits(value,r->altitude); text(value,x+252,y+53); text("ft",x+301,y+53);
        }
    }
    typedef unsigned (*Fit)(const char *,unsigned,unsigned,unsigned,unsigned,unsigned);
    Fit fit=(Fit)ROM(0x20141fc8);
    const char *body=v->body;
    for (unsigned baseline=y+83;*body && baseline<=243;baseline+=12) {
        unsigned n=strlen(body), count=fit(body,n,1,12,0,PANEL_SPLIT-x-12);
        if (!count || count>n) break;
        label_span(body,count,x+10,baseline,12,WHITE,0);
        body+=count;
    }
    if (v->newer) button("NEWER",DETAIL_NEWER,246,51);
    if (v->older) button("OLDER",DETAIL_OLDER,246,53);
    button("BACK",DETAIL_BACK,246,51);
}

struct point { uint16_t x,y; };
enum { UI_LAYER=7, POPUP_RECT=1518, DIAL_LEFT=10, DIAL_TOP=57 };
#define DIAL_MASK ((void (*)(unsigned,unsigned,unsigned,unsigned,const struct point *,unsigned))ROM(0x201422f0))
#define DIAL_IMAGE ((void (*)(unsigned,unsigned,unsigned,const struct point *))ROM(0x20142104))
#include "aprs-stock-dial.h"

static void popup_border(unsigned position,unsigned now)
{
    /* Same cyan position and lavender general-message border cycle as APRS. */
    static const uint8_t strength[]={235,233,230,224,216,206,194,182,168,156,143,132,121,113,107,103,102};
    unsigned phase=(now/80)&31;
    float k=strength[phase>16?32-phase:phase]/65025.f;
    float color[]={k*(position?74:172),k*(position?197:152),k*(position?231:237),1};
    fill(color,POP_L,POP_T,POP_R-POP_L+1,1);
    fill(color,POP_L,POP_B,POP_R-POP_L+1,1);
    fill(color,POP_L,POP_T+1,1,POP_B-POP_T-1);
    fill(color,POP_R,POP_T+1,1,POP_B-POP_T-1);
}

static void popup_back(void)
{
    const struct point icon={26,11};
    ((void (*)(unsigned,unsigned,unsigned))ROM(0x201430e4))(7,1702,43);
    ((void (*)(unsigned,unsigned,unsigned,unsigned,unsigned))ROM(0x2014429c))(7,1702,174,173,172);
    DIAL_IMAGE(7,1702,236,&icon);
}

static void popup_badge(unsigned source)
{
    enum { X=306,Y=29,W=68,H=20 };
    static const uint16_t colors[]={0,0x18c4,0x2987,0x426a,0x5b2e};
    static const uint8_t corner[5][5]={{0,0,1,3,4},{0,2,3,1,0},{1,3,0,0,0},{3,1,0,0,0},{4,0,0,0,0}};
    for (unsigned y=0;y<H;++y) {
        uint16_t pixels[W];
        unsigned dy=y<H/2?y:H-1-y;
        for (unsigned x=0;x<W;++x) {
            unsigned dx=x<W/2?x:W-1-x;
            pixels[x]=colors[dx<5 && dy<5?corner[dy][dx]:(dx==0 || dy==0)*4];
        }
        blit_pixels(pixels,X,Y+y,W,1);
    }
    label(source==2?"MANUAL":source==1?"GPS":"NO FIX",X+W/2,42,12,source?WHITE:MUTED,1);
}

static char *append(char *dest,const char *s)
{
    while (*s) *dest++=*s++;
    *dest=0;
    return dest;
}

static void ddm(char value[16],float degrees,unsigned longitude)
{
    unsigned scaled=(unsigned)((degrees<0?-degrees:degrees)*6000.f+.5f);
    unsigned d=scaled/6000, minutes=scaled%6000;
    char *p=value;
    if (longitude) *p++='0'+d/100;
    *p++='0'+d/10%10; *p++='0'+d%10;
    *p++='\xdf';
    *p++='0'+minutes/1000; *p++='0'+minutes/100%10;
    *p++='.'; *p++='0'+minutes/10%10; *p++='0'+minutes%10; *p++='\'';
    *p++=degrees<0?(longitude?'W':'S'):(longitude?'E':'N');
    *p=0;
}

static void popup_line(const char *key_name,const char *value,unsigned y)
{
    label(key_name,116,y,14,MUTED,0);
    label(value,211,y,16,WHITE,0);
}

static void popup_text(const char *body,unsigned first,unsigned step,unsigned last,unsigned font,unsigned color,unsigned width)
{
    typedef unsigned (*Fit)(const char *,unsigned,unsigned,unsigned,unsigned,unsigned);
    Fit fit=(Fit)ROM(0x20141fc8);
    for (unsigned y=first;*body && y<=last;y+=step) {
        unsigned n=strlen(body), count=fit(body,n,1,font,0,width);
        if (!count || count>n) break;
        if (count<n && y==last) {
            count=fit(body,n,1,font,0,width-20);
            label_span(body,count,14,y,font,color,0);
            label("...",14+width-18,y,font,color,0);
            return;
        }
        if (font==16 && count<n && body[count]!=' ') {
            unsigned word=count;
            while (word && body[word-1]!=' ') --word;
            if (word) count=word;
        }
        label_span(body,count,14,y,font,color,0);
        body+=count;
        if (font==16) while (*body==' ') ++body;
    }
}

static void popup(const struct Snapshot *v,unsigned now)
{
    const struct Record *r=&v->detail;
    const unsigned distance=r->range;
    static const float black[]={0,0,0,1}, divider[]={.28f,.32f,.37f,1};
    fill(black,POP_L,POP_T,POP_R-POP_L+1,POP_B-POP_T+1);
    fill(divider,14,52,360,1);
    label(r->position?"ACARS POSITION":"ACARS MESSAGE",14,44,18,WHITE,0);
    char value[24];
    if (r->position) {
        popup_badge(v->site_valid);
        fill(divider,104,65,1,129);
        dial_face(distance && r->bearing<360 ? r->bearing : -1);
        if (distance) { digits(value,r->km); append(value+strlen(value)," km"); }
        else append(value,"-- km");
        label(value,55,166,strlen(value)>7?18:22,WHITE,1);
        if (distance && r->bearing<360) {
            static const char *const compass[]={"N","NE","E","SE","S","SW","W","NW"};
            unsigned b=r->bearing;
            value[0]='0'+b/100; value[1]='0'+b/10%10; value[2]='0'+b%10;
            append(append(value+3,"\xdf "),compass[((b+22)/45)%8]);
        } else append(value,"--");
        label(value,55,190,15,MUTED,1);
        flag(r->flag,116,68);
        label(*r->reg?r->reg:"--",148,80,22,WHITE,0);
        popup_line("FLIGHT",*r->flight?r->flight:"--",104);
        ddm(value,r->latitude,0); popup_line("LAT",value,123);
        ddm(value,r->longitude,1); popup_line("LON",value,142);
        if (r->altitude==INT32_MIN) append(value,"--");
        else { digits(value,r->altitude); append(value+strlen(value)," ft"); }
        popup_line("ALT",value,161);
        append(append(value,r->time),"  "); append(value+strlen(value),r->label); popup_line("RX",value,180);
        popup_text(v->body,233,13,259,11,MUTED,265);
    } else {
        flag(r->flag,14,66);
        label(*r->reg?r->reg:"--",46,78,22,WHITE,0);
        label("FLIGHT",14,109,14,MUTED,0); label(*r->flight?r->flight:"--",90,109,16,WHITE,0);
        label("RX",14,128,14,MUTED,0); label(r->time,90,128,16,WHITE,0);
        label(r->label,195,128,16,WHITE,0);
        popup_text(v->body,151,19,208,16,WHITE,360);
    }
    popup_back();
    popup_border(r->position,now);
}

static const struct Record *position_for_row(const struct Session *s,const struct Record *row,unsigned now)
{
    if (!site.valid) return 0;
    if (fresh(row,&site,now)) return row;
    for (unsigned i=0;i<s->count;++i) {
        const struct Record *p=at(s,i);
        if (p->flight_id==row->flight_id && fresh(p,&site,now)) return p;
    }
    return 0;
}

unsigned acars_draw(unsigned now,unsigned home_visible,unsigned repaint,unsigned controls)
{
    finish_stop();
    struct Snapshot v={0};
    unsigned flags=lock();
    struct Session *s=session;
    if (!s || stopping) { unlock(flags); return 0; }
    s->now=now;
    if (!home_visible || (controls && (s->page==HOME || s->page==ALERT))) {
        if (s->page==ALERT) s->page=HOME;
        s->pending=0;
        s->dirty=1;
        unlock(flags);
        return 0;
    }
    if (s->page==HOME && s->pending) {
        s->shown=s->pending; s->pending=0; s->opened=now; s->page=ALERT; s->dirty=1;
    }
    if (s->page==ALERT && now-s->opened>=5000) { s->page=HOME; unlock(flags); return 0; }
    if (s->page==HOME) { unlock(flags); return 0; }
    unsigned mask=0;
    struct Site here=site;
    v.site_valid=here.valid;
    v.radar_km=s->radar_km;
    if (s->page==RADAR) {
        uint8_t list[CAPACITY];
        v.total=flights(s,list);
        if (s->first>=v.total) s->first=0;
        v.first=s->first;
        for (unsigned i=0;i<ROWS && s->first+i<v.total;++i) {
            const struct Record *row=at(s,list[s->first+i]);
            const struct Record *pos=position_for_row(s,row,now);
            struct Record *out=&v.rows[v.count++];
            *out=*row;
            if (pos) {
                out->latitude=pos->latitude;
                out->longitude=pos->longitude;
                out->range=1;
                mask|=1u<<i;
            }
        }
    }
    unsigned full=repaint || s->dirty || mask!=s->range_mask;
    unsigned interval=s->page==RADAR?125:s->page==ALERT?80:0;
    if (!full && (!interval || now-s->radar_at<interval)) {
        unsigned page=s->page;
        unlock(flags);
        struct Paint p;
        if (page==ALERT || !begin(&p,7)) return 0;
        folded=1;
        // A native incremental frame can republish the waterfall under the UI.
        finish(&p,0,TOP,480,272-TOP,0,controls);
        return page;
    }
    const struct Record *selected=0;
    if (s->page==ALERT) {
        unsigned i=0;
        while (i<s->count && at(s,i)->id!=s->shown) ++i;
        if (i==s->count) { s->page=HOME; unlock(flags); return 0; }
        selected=at(s,i);
    } else if (s->page==DETAIL) {
        const struct Record *r=message(s,0);
        if (!r) { s->page=RADAR; s->dirty=1; unlock(flags); return 0; }
        selected=r;
        s->detail_id=r->id;
        v.newer=message(s,-1)!=0;
        v.older=message(s,1)!=0;
    }
    if (selected) {
        v.detail=*selected;
        memcpy(v.body,((const struct Message *)selected)->body,sizeof v.body);
    }
    v.selected=s->selected;
    v.page=s->page;
    s->dirty=0; s->range_mask=mask; s->radar_at=now;
    unlock(flags);
    for (unsigned i=0;i<v.count;++i)
        if (v.rows[i].range) project(&v.rows[i],&v.rows[i],&here);
    if (here.valid && fresh(&v.detail,&here,now)) project(&v.detail,&v.detail,&here);
    struct Paint p;
    if (!begin(&p,7)) {
        flags=lock();
        if (session==s && !stopping) s->dirty=1;
        unlock(flags);
        return 0;
    }
    folded=v.page!=ALERT;
    if (v.page==RADAR) {
        radar(&v,now);
        if (full) history(&v);
        finish(&p,0,TOP,480,272-TOP,0,controls);
    } else if (v.page==ALERT) {
        if (full) popup(&v,now);
        else popup_border(v.detail.position,now);
        finish(&p,POP_L,POP_T,POP_R-POP_L+1,POP_B-POP_T+1,!full,0);
    } else {
        report(&v);
        finish(&p,0,TOP,480,272-TOP,0,controls);
    }
    return v.page;
}
