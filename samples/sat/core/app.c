#include "icap.h"
#include "fw_target.h"
#include "catalog.h"
#include "gps.h"
#include "tuner.h"
#include "civ_queue.h"
#include "sat_control.h"
#include "radio_session.h"
#include "pass_status.h"
#include "satellite_display.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
static Orbit orbit,scan_orbit;static Api*api;
static char lines[8][32];
static void show(unsigned n,const char*s){api->line(n,s);}
static void message(const char*s){api->clear();show(0,"SAT / IC-705");char panel[32];snprintf(panel,sizeof(panel),"%s",s);show(2,panel);satellite_display_text(s);}
static void freq(char*b,uint32_t hz){snprintf(b,16,"%03lu.%03lu.%03lu",(unsigned long)(hz/1000000),(unsigned long)((hz/1000)%1000),(unsigned long)(hz%1000));}
#ifndef ISS_HOST_TEST
__attribute__((section(".entry")))
#endif
int app_main(Api*a){
 if(!a||a->abi!=3||a->radio!=SAT_RADIO_ID||a->build!=SAT_BUILD_ID||a->size<0x54||!a->line||!a->clear||!a->sleep||!a->stop||!a->clock||!a->ticks||!a->radio_state||!a->open||!a->read||!a->close)return -1;
#ifdef SAT_DECODE_WINDOW
 if(!satellite_decode_ready(a)){a->clear();a->line(0,"SAT DECODE / select SAT");a->line(2,"Use RTTY mode button, then FM");return -1;}
#endif
 api=a;
#ifndef ISS_HOST_TEST
 if((uintptr_t)a->radio_state!=SAT_STATE_FN||(uintptr_t)a->clock!=SAT_CLOCK_FN){a->clear();show(0,"Tracker requires pinned " SAT_FW_NAME);while(!a->stop())a->sleep(250);return -1;}
#endif
 satellite_display_begin(a);satellite_display_text(SAT_DISPLAY_TEXT("STARTING SAT","Starting satellite tracking."));
 civ_trace_start();
 int startup=catalog_startup(a,&scan_orbit);
 if(startup==-2){satellite_display_end();return 0;}
 if(startup){message(catalog_error());while(!a->stop()){satellite_display_poll();a->sleep(250);}satellite_display_end();return -1;}
 uint32_t prev=0,planned_at=0;double oldlat=1000,oldlon=1000;int planning=1,active=-1,session=0,logged=0;const char*bridge="";
 while(!a->stop()){
  RadioClock c;GpsPosition pos;
  if(a->clock(&c)||c.year<2025||c.year>2099||c.month<1||c.month>12||c.day<1||c.day>31||c.hour>23||c.minute>59||c.second>59){message(SAT_DISPLAY_TEXT("Set radio clock to UTC","Please set the radio clock to UTC."));a->sleep(250);continue;}
  uint32_t now=utc_seconds(c.year,c.month,c.day,c.hour,c.minute,c.second);
  if(gps_read(&pos)!=GPS_OK){if(session)sat_control_tick(a,0,0,0,0,0);message(SAT_DISPLAY_TEXT("Waiting for GPS","Waiting for a valid GPS position."));a->sleep(500);continue;}
  int reset=!prev||now<prev||now-prev>5||fabs(pos.lat-oldlat)>.02||fabs(pos.lon-oldlon)>.02||now-planned_at>=3600;
  if(reset){catalog_plan_reset(now);planned_at=now;planning=1;}
  else if(catalog_plan_refresh(now))planning=1;prev=now;oldlat=pos.lat;oldlon=pos.lon;
  if(planning)planning=!catalog_plan_step(now,pos.lat,pos.lon,&scan_orbit);
  int desired=planning&&active<0?-1:catalog_choose(now);RadioState radio={0};int have=a->radio_state(&radio)==0;
  int switch_wait=0;
  if(desired>=0&&desired!=active&&!strstr(bridge,"STOP:")){
   if(!have||radio.tx)switch_wait=1;
   else{
    Satellite*p=&satellites[desired];char label[SAT_DISPLAY_CAP];snprintf(label,sizeof(label),SAT_DISPLAY_TEXT("SWITCH %s","Switching to %s."),p->name);satellite_display_text(label);
    if(sat_control_profile(a,p->rx,p->tx,p->tone)){message(SAT_DISPLAY_TEXT("Switch: wait for radio RX","Release PTT to switch satellites."));a->sleep(100);continue;}
    if(catalog_orbit(p,&orbit)){p->valid=0;active=-1;continue;}
    active=desired;
   }
  }
  if(active<0||desired<0){if(session)sat_control_tick(a,0,0,0,0,0);message(planning?SAT_DISPLAY_TEXT("Finding satellite passes","Searching for satellite passes."):switch_wait?SAT_DISPLAY_TEXT("Release PTT to select satellite","Release PTT to switch satellites."):SAT_DISPLAY_TEXT("No pass in next 24 hours","No pass in the next 24 hours."));a->sleep(planning?10:250);continue;}
  Satellite*p=&satellites[active];Look q;
  if(fabs((double)now-p->epoch)>7*86400||orbit_look_profile(&orbit,now,pos.lat,pos.lon,0,p->rx,p->tx,&q)){
   if(session)sat_control_tick(a,0,0,1,0,0);message(SAT_DISPLAY_TEXT("Orbit expired / restart SAT","Orbital data has expired. Restart SAT."));a->sleep(500);continue;
  }
  session=1;int captured=radio_session_capture(a);
  bridge=captured==1?sat_control_tick(a,q.down_hz,q.up_hz,1,1,0):radio_session_status();
  snprintf(lines[0],32,"%s / FM REPEATER %s",p->name,q.el>=0?"IN RANGE":"BELOW");
  snprintf(lines[1],32,"%02u:%02u:%02u UTC  GPS FIX",c.hour,c.minute,c.second);
  snprintf(lines[2],32,"AZ %03d EL %+03d %5ldkm",(int)(q.az+.5),(int)q.el,(long)(q.range+.5));
  uint32_t rx=sat_control_rx(),up=sat_control_up();char f[16];
  freq(f,rx?rx:(uint32_t)q.down_hz);snprintf(lines[3],32,rx?"RX A %s":"RX target %s",f);
  freq(f,up?up:(uint32_t)q.up_hz);snprintf(lines[4],32,up?"TX B %s SPLIT":"TX target %s",f);
  if(switch_wait)snprintf(lines[5],32,"%s waits for RX",satellites[desired].name);
  else if(planning&&!p->done)snprintf(lines[5],32,"Updating satellite passes");
  else pass_status_format(lines[5],32,p->name,now,p->aos,p->los,q.el>=0,1);
  if(p->tone)snprintf(lines[6],32,"CTCSS %u.%u Hz / priority %u",p->tone/10,p->tone%10,(unsigned)active+1);
  else snprintf(lines[6],32,"No CTCSS / priority %u",(unsigned)active+1);
  lines[7][0]=0;if(strstr(bridge,"STOP:")||strstr(bridge,"ERROR")||strstr(bridge,"SAVE:"))snprintf(lines[7],32,"%s",bridge);
  if(captured<0&&(strstr(bridge,"CIV")||strstr(bridge,"UNSUPPORTED"))){
   if(!logged){logged=1;civ_trace_save(a);}
  }
  for(unsigned i=0;i<8;i++)show(i,lines[i]);
#ifdef SAT_DECODE_WINDOW
  satellite_decode_tracking(p->name,(int)(q.az+.5),(int)q.el,(unsigned)(q.range+.5),rx?rx:(uint32_t)q.down_hz,up?up:(uint32_t)q.up_hz,have&&radio.tx);
#endif
  if(have&&radio.tx)satellite_display_text(SAT_DISPLAY_TEXT("TRANSMITTING","Transmitting. Tracking continues."));
  else if(captured<0)satellite_display_text(SAT_DISPLAY_TEXT("SAVE FAILED","Unable to save the radio settings."));
  else if(!captured)satellite_display_text(strstr(bridge,"WAIT CI-V")?SAT_DISPLAY_TEXT("WAIT CI-V","Waiting for the radio to respond."):strstr(bridge,"WAIT FOR RX")?SAT_DISPLAY_TEXT("WAIT FOR RX","Release PTT to prepare tracking."):SAT_DISPLAY_TEXT("SAVE RADIO","Saving the original radio settings."));
  else if(lines[7][0])satellite_display_text(strstr(bridge,"ERROR")?SAT_DISPLAY_TEXT("TUNING ERROR","Unable to adjust the radio frequencies."):SAT_DISPLAY_TEXT("TUNING STOP","Frequency adjustment has stopped."));
  else if(switch_wait){char label[SAT_DISPLAY_CAP];snprintf(label,sizeof(label),SAT_DISPLAY_TEXT("%s WAIT","Release PTT to switch to %s."),satellites[desired].name);satellite_display_text(label);}
  else if(planning)satellite_display_text(SAT_DISPLAY_TEXT("CALCULATING PASSES","Searching for satellite passes."));
  else if(sat_control_preparing()){char label[SAT_DISPLAY_CAP];snprintf(label,sizeof(label),SAT_DISPLAY_TEXT("SETUP %s","Preparing %s for tracking."),p->name);satellite_display_text(label);}
  else if(sat_control_updating()){char label[SAT_DISPLAY_CAP];snprintf(label,sizeof(label),SAT_DISPLAY_TEXT("DOPPLER %s","Adjusting %s for Doppler."),p->name);satellite_display_text(label);}
  else{
#ifdef SAT_DECODE_WINDOW
   satellite_decode_pass(p->name,now,p->aos,p->los,q.el>=0,1);
#else
   char pages[2][21];unsigned n=pass_status_pages(pages,p->name,now,p->aos,p->los,q.el>=0,1);satellite_display_pages(pages[0],n>1?pages[1]:0);
#endif
  }
  a->sleep(100);
 }
 a->clear();show(0,"SAT / STOP");show(2,"1 Drain radio commands");
#ifdef SAT_DECODE_WINDOW
 satellite_decode_notice("Stopping satellite tracking.");
#endif
 if(session)sat_control_finish(a);
 show(2,"2 Release status text");
#ifndef SAT_DECODE_WINDOW
 satellite_display_end();
#endif
 if(!session){
#ifdef SAT_DECODE_WINDOW
  satellite_display_end();
#endif
  return 0;
 }
#ifdef SAT_DECODE_WINDOW
 satellite_decode_notice("Restoring the original radio settings.");
#endif
 show(2,"3 Restore radio settings");uint32_t start=a->ticks();int restored;
 while((restored=radio_session_restore(a))==0&&a->ticks()-start<30000){show(3,radio_session_status());a->sleep(50);}
#ifdef SAT_DECODE_WINDOW
 satellite_decode_finish(restored);
#endif
 show(2,restored==1?"STOP complete":"STOP: restore incomplete");show(3,restored==1?"Original settings restored":radio_session_status());
 return restored==1?SAT_APP_OK:SAT_APP_RESTORE_FAILED;
}
