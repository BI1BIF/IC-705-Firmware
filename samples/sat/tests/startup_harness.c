#define ISS_HOST_TEST 1
#include "../core/app.c"
#include <assert.h>
Satellite satellites[SAT_MAX];unsigned satellite_count=1;
static int restore_result=1;
static unsigned elapsed,sleeps,limit=12,commands,restores,scans,profiles;
static unsigned choices,gap_ticks;
static int gap,missing,fix=1,expired,display_closed,controller_finished;
static char screen[8][64];static unsigned started,saw_start,saw_calc,saw_switch,saw_setup,saw_doppler,saw_wait;
static void clear_screen(void){memset(screen,0,sizeof(screen));}
static void line(unsigned n,const char*s){assert(n<8&&strlen(s)<32);snprintf(screen[n],64,"%s",s);}
static void sleep_ms(unsigned n){elapsed+=n;sleeps++;}
static int stopped(void){return sleeps>=limit;}
static uint32_t ticks(void){return elapsed;}
static int clock_read(RadioClock*c){*c=(RadioClock){2026,11,21,12,0,0,6};return 0;}
static int state(void*p){*(RadioState*)p=(RadioState){437800000,145990000,0xa0,0,0};return 0;}
static int open_(const char*n,unsigned f){(void)n;(void)f;return -1;}static int read_(int f,void*b,int n){(void)f;(void)b;(void)n;return -1;}static int close_(int f){(void)f;return 0;}
uint32_t utc_seconds(int y,int m,int d,int h,int min,int s){(void)y;(void)m;(void)d;(void)h;(void)min;(void)s;return 1000000;}
int catalog_startup(Api*a,Orbit*o){(void)a;(void)o;assert(started);if(missing)return -1;satellites[0]=(Satellite){.name="ISS",.norad=25544,.rx=437800000,.tx=145990000,.tone=670,.valid=1,.epoch=1000000-(expired?8*86400:0)};return 0;}
const char*catalog_error(void){return "No usable orbit / update SD";}
int catalog_plan_refresh(uint32_t n){(void)n;return 0;}
void catalog_plan_reset(uint32_t n){(void)n;scans=0;}
int catalog_plan_step(uint32_t n,double lat,double lon,Orbit*o){(void)lat;(void)lon;(void)o;scans++;satellites[0].aos=n+30;satellites[0].los=n+90;return scans>=3;}
int catalog_choose(uint32_t n){(void)n;assert(scans>=3);choices++;return gap&&choices>=2&&choices<=4?-1:0;}
int catalog_orbit(const Satellite*p,Orbit*o){o->epoch=p->epoch;return 0;}
int orbit_look_profile(Orbit*o,uint32_t n,double la,double lo,double al,uint32_t d,uint32_t u,Look*q){(void)o;(void)n;(void)la;(void)lo;(void)al;*q=(Look){0,-10,1000,0,(int32_t)d,(int32_t)u};return 0;}
int gps_read(GpsPosition*p){*p=(GpsPosition){0,0,fix};return fix?GPS_OK:GPS_NO_FIX;}
void civ_trace_start(void){}void civ_trace_save(Api*a){(void)a;}
const char*radio_session_debug(void){return "TEST SAVE PHASE";}
const char*civ_busy_status(void){return "TEST BUSY STATE";}
void satellite_display_pages(const char*a,const char*b){assert(a&&strlen(a)<=20&&(!b||strlen(b)<=20));if(strstr(a,"WAIT ISS ON"))saw_wait=1;}
void satellite_display_begin(Api*a){(void)a;started=1;}void satellite_display_text(const char*s){assert(started);
 if(!strcmp(s,"STARTING SAT"))saw_start=1;if(strstr(s,"Finding satellite passes")||!strcmp(s,"CALCULATING PASSES"))saw_calc=1;
 if(!strcmp(s,"SWITCH ISS"))saw_switch=1;if(!strcmp(s,"SETUP ISS"))saw_setup=1;if(!strcmp(s,"DOPPLER ISS"))saw_doppler=1;
}
void satellite_display_poll(void){}
int sat_control_preparing(void){return commands<2;}
int sat_control_updating(void){return commands==2;}
void satellite_display_end(void){assert(!commands||controller_finished);display_closed=1;}
int sat_control_profile(Api*a,uint32_t d,uint32_t u,unsigned tone){(void)a;assert(d==437800000&&u==145990000&&tone==670);profiles++;return 0;}
int radio_session_capture(Api*a){(void)a;assert(scans>=3&&profiles);return 1;}
const char*radio_session_status(void){return "TEST SESSION";}
const char*sat_control_tick(Api*a,uint32_t d,uint32_t u,int g,int v,int stop){(void)a;(void)d;(void)u;(void)g;(void)v;(void)stop;if(gap&&choices>=2&&choices<=4){assert(!d&&!u&&!g&&!v);gap_ticks++;}commands++;return "SAT RX";}
uint32_t sat_control_rx(void){return 437800000;}uint32_t sat_control_up(void){return 145990000;}
void sat_control_finish(Api*a){(void)a;controller_finished=1;}
int radio_session_restore(Api*a){(void)a;assert(display_closed);restores++;return restore_result;}
int main(int argc,char**argv){assert(argc==2);if(!strcmp(argv[1],"cancel"))limit=1;gap=!strcmp(argv[1],"gap");missing=!strcmp(argv[1],"missing");fix=strcmp(argv[1],"no-fix")!=0;expired=!strcmp(argv[1],"expired");
 restore_result=!strcmp(argv[1],"restore-fail")?-1:!strcmp(argv[1],"restore-timeout")?0:1;
 Api a={.abi=3,.radio=0x705,.build=0x07051405,.size=0x54,.line=line,.clear=clear_screen,.open=open_,.read=read_,.close=close_,.sleep=sleep_ms,.ticks=ticks,.radio_state=state,.stop=stopped,.clock=clock_read};int rc=app_main(&a);
 assert(rc==((!missing&&fix&&!expired&&limit>1&&restore_result!=1)?SAT_APP_RESTORE_FAILED:missing?-1:0));
 assert(saw_start&&display_closed);if(!missing&&fix&&!expired&&limit>1&&!gap)assert(saw_calc&&saw_switch&&saw_setup&&saw_doppler&&saw_wait);
 if(missing||!fix||expired||limit==1){assert(!commands&&!restores);}else{assert(commands&&restores>=1&&profiles==1);if(gap)assert(gap_ticks==3);}return 0;}

const char *satellite_display_debug(unsigned row){(void)row;return "UI diagnostics";}
