/* A rejected submit can return positive 2 without queuing anything. Never pass
   it to the stock wait loop. Keep valid in-flight buffers until completion. */
#include <stdint.h>
extern int native_sd_open(const char *,unsigned,int *,unsigned);
extern int native_sd_read(int,void *,unsigned,unsigned *),native_sd_close(int,unsigned);
extern int native_sd_wait(int,unsigned);
extern unsigned sd_app_card_ready(void);
static int finish(int token,unsigned command)
{
    if(token<=0 || ((unsigned)token&255)!=command)return -1;
    /* Preserve the stock active-file accounting used by card unmount/USB. */
    return native_sd_wait(token,0x46);
}
int sd_open(const char *path,unsigned mode,int *fd)
{
    return sd_app_card_ready()?finish(native_sd_open(path,mode,fd,0),15):-1;
}
int sd_read(int fd,void *p,unsigned bytes,unsigned *count)
{
    return sd_app_card_ready()?finish(native_sd_read(fd,p,bytes,count),17):-1;
}
int sd_close(int fd)
{
    return sd_app_card_ready()?finish(native_sd_close(fd,0),16):-1;
}
