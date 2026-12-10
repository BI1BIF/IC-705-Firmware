/* Display-only adaptation. Never pass this synthetic record to the RF consumer. */
#include "aprs-is.h"
#include "aprs-j140-popup.h"
#include <string.h>

static unsigned address(uint8_t *out,const char *p,unsigned n)
{
    unsigned at=0,ssid=0;
    while (at<n && p[at]!='-') {
        unsigned ch=(unsigned char)p[at];
        if (at>=6 || !((ch>='A' && ch<='Z') || (ch>='0' && ch<='9'))) return 0;
        out[at]=ch<<1;++at;
    }
    if (!at) return 0;
    for (unsigned i=at;i<6;++i) out[i]=' '<<1;
    if (at<n) {
        if (++at==n || n-at>2) return 0;
        for (;at<n;++at) {
            if (p[at]<'0' || p[at]>'9') return 0;
            ssid=ssid*10+p[at]-'0';
        }
        if (ssid>15) return 0;
    }
    out[6]=0x60+2*ssid;return 1;
}

/* 1 = decoded with existing APRS business parser; 0 = keep raw text only.
   Long IS payloads and non-AX.25 SSIDs must not be silently truncated. */
unsigned aprsis_decode(const char *line,struct popup_packet *packet)
{
    unsigned size=0,split=0,dest=0,end=0;
    while (size<APRSIS_LINE && line[size]) ++size;
    if (size>APRSIS_LINE-2) return 0;
    while (split<size && line[split]!='>') ++split;
    if (split==size) return 0;
    dest=split+1;end=dest;
    while (end<size && line[end]!=',' && line[end]!=':') ++end;
    unsigned info=end;
    while (info<size && line[info]!=':') ++info;
    if (info+1>=size || size-info-1>FRAME_MAX-18) return 0;
    struct output_frame record={0};
    if (!address(record.bytes+7,line,split) || !address(record.bytes,line+dest,end-dest)) return 0;
    record.bytes[13]|=1;record.bytes[14]=3;record.bytes[15]=0xf0;
    memcpy(record.bytes+16,line+info+1,size-info-1);
    record.length=size-info-1+18;
    memset(packet,0,sizeof(*packet));
    aprs_parse_packet(packet,&record);
    return 1;
}
