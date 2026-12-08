#include "pass_status.h"
#include <stdio.h>
static unsigned leap(unsigned y){return y%4==0&&(y%100!=0||y%400==0);}
static void date(uint32_t utc,unsigned *day,unsigned *month){
 unsigned days=utc/86400,y=1970;
 for(;;){unsigned n=365+leap(y);if(days<n)break;days-=n;y++;}
 static const unsigned char lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
 unsigned m=0;while(m<11){unsigned n=lengths[m]+(m==1&&leap(y));if(days<n)break;days-=n;m++;}
 *day=days+1;*month=m+1;
}
static unsigned remaining(uint32_t now,uint32_t los){uint32_t n=los>now?los-now:0;return n>59999?59999:n;}
void pass_status_format(char*out,size_t size,const char*name,uint32_t now,uint32_t aos,uint32_t los,int in_range,int complete){
 if(in_range){
  if(!los)snprintf(out,size,"%s pass / finding end",name);
  else if(los<=now)snprintf(out,size,"%s pass ending",name);
  else{unsigned n=remaining(now,los);snprintf(out,size,"%s pass: %u:%02u left",name,n/60,n%60);}
 }else if(aos>now){
  unsigned day,month;date(aos,&day,&month);
  snprintf(out,size,"Waiting for %s %02u.%02u. %02u:%02u",name,day,month,(unsigned)((aos/3600)%24),(unsigned)((aos/60)%60));
 }else if(complete)snprintf(out,size,"No %s pass in next 24 hours",name);
 else snprintf(out,size,"Finding next %s pass",name);
}

unsigned pass_status_pages(char pages[2][21],const char*name,uint32_t now,uint32_t aos,uint32_t los,int in_range,int complete){
 pages[0][0]=pages[1][0]=0;
 if(in_range){
  if(!los)snprintf(pages[0],21,"%s --:--",name);
  else{unsigned n=remaining(now,los);snprintf(pages[0],21,"%s %u:%02u",name,n/60,n%60);}
 }
 else if(aos>now)snprintf(pages[0],21,"WAIT %s ON %02u:%02u",name,(unsigned)((aos/3600)%24),(unsigned)((aos/60)%60));
 else snprintf(pages[0],21,complete?"NO PASS 24H":"FIND PASSES");
 return 1;
}
