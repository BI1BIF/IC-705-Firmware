/* SD worker owns both file handles. The catalog stores one region ID per grid cell. */
#include "map.h"
#include "aprs-map-control.h"
#include <string.h>

extern int net_file_open(const char *,unsigned,int *),net_file_close(int);
extern int net_file_read(int,void *,unsigned,unsigned *);
extern int net_file_seek(int,int,unsigned,unsigned *);

enum { MAGIC=0x31585441, MAX_REGIONS=32, NAME_LEN=12 };
static struct atlas_header {
    unsigned magic, shift, left, top, width, height, count;
} atlas;
static char names[MAX_REGIONS][NAME_LEN];
static int catalog=-1, map_file=-1, active=-1;
static unsigned first_cell, last_cell, missing;
static uint8_t last_region;

static unsigned read_at(int handle,unsigned offset,void *out,unsigned n)
{
    unsigned actual=0,at;
    return handle>=0 && !net_file_seek(handle,(int)offset,0,&at) && at==offset &&
           !net_file_read(handle,out,n,&actual) ? actual : 0;
}

static unsigned close_file(int *handle)
{
    if (*handle>=0 && net_file_close(*handle)) return 0;
    *handle=-1;
    return 1;
}

unsigned map_card_active(void)
{
    return map_file>=0 || catalog>=0;
}

unsigned map_card_stop(void)
{
    map_cancel();
    active=-1;
    unsigned map_closed=close_file(&map_file);
    unsigned index_closed=close_file(&catalog);
    return map_closed && index_closed;
}

static unsigned valid_names(void)
{
    for (unsigned i=0;i<atlas.count;++i) {
        unsigned n=0;
        while (n<8 && ((names[i][n]>='A' && names[i][n]<='Z') ||
               (names[i][n]>='0' && names[i][n]<='9') || names[i][n]=='-')) ++n;
        if (!n || n>7 || memcmp(names[i]+n,".MAP",5)) return 0;
    }
    return 1;
}

unsigned map_card_catalog(void)
{
    return catalog>=0 && atlas.count!=0;
}

unsigned map_card_overview(void)
{
    return active==0;
}

unsigned map_card_begin(void)
{
    if (!map_card_stop()) return 0;
    atlas.count=missing=0;
    last_cell=~0u;
    if (net_file_open("C:\\IC-705\\MAPS\\ATLAS.IDX",0,&catalog)) { catalog=-1;return 1; }
    unsigned bytes, cells;
    if (net_file_seek(catalog,0,2,&bytes) || bytes>0x7fffffffu ||
        read_at(catalog,0,&atlas,sizeof atlas)!=sizeof atlas || atlas.magic!=MAGIC ||
        !atlas.count || atlas.count>MAX_REGIONS || atlas.shift<8 || atlas.shift>18 ||
        !atlas.width || !atlas.height) goto invalid;
    cells=1u<<(26-atlas.shift);
    if (atlas.left>=cells || atlas.top>=cells ||
        atlas.width>cells-atlas.left || atlas.height>cells-atlas.top) goto invalid;
    first_cell=sizeof atlas+atlas.count*NAME_LEN;
    if (bytes<first_cell || (bytes-first_cell)/atlas.width!=atlas.height ||
        (bytes-first_cell)%atlas.width ||
        read_at(catalog,sizeof atlas,names,atlas.count*NAME_LEN)!=atlas.count*NAME_LEN ||
        !valid_names()) goto invalid;
    return 1;
invalid:
    atlas.count=0;
    return close_file(&catalog);
}

static unsigned region_at(unsigned x,unsigned y)
{
    unsigned column=(x>>atlas.shift)-atlas.left, row=(y>>atlas.shift)-atlas.top;
    if (column>=atlas.width || row>=atlas.height) return 0;
    unsigned cell=first_cell+row*atlas.width+column;
    if (cell!=last_cell) {
        uint8_t id=0;
        if (read_at(catalog,cell,&id,1)!=1) return 0;
        last_cell=cell;
        last_region=id<=atlas.count ? id : 0;
    }
    return last_region;
}

static unsigned open_map(int id,const char *name)
{
    char path[sizeof "C:\\IC-705\\MAPS\\"+NAME_LEN];
    const char directory[]="C:\\IC-705\\MAPS\\";
    memcpy(path,directory,sizeof directory);
    strcpy(path+sizeof directory-1,name);
    if (net_file_open(path,0,&map_file)) { map_file=-1;return 0; }
    unsigned bytes;
    if (net_file_seek(map_file,0,2,&bytes) || !map_load(bytes)) {
        close_file(&map_file);
        return 0;
    }
    active=id;
    return 1;
}

int map_card_focus(unsigned x,unsigned y,unsigned zoom)
{
    unsigned detail=map_card_catalog() && zoom>=MAP_ATLAS_DETAIL_ZOOM ? region_at(x,y) : 0;
    if (detail && (missing & (1u<<(detail-1)))) detail=0;
    int id=map_card_catalog() ? (int)detail : MAX_REGIONS+1;
    if (active==id) return 0;
    if (!close_file(&map_file)) return -1;
    active=-1;
    map_cancel();
    if (detail) {
        if (open_map(id,names[id-1])) return 1;
        if (map_file>=0) return -1;
        missing|=1u<<(detail-1);
    }
    if (map_card_catalog() && open_map(0,"OVERVIEW.MAP")) return 1;
    if (map_file>=0) return -1;
    return open_map(MAX_REGIONS+1,"BEIJING.MAP") ? 1 : -1;
}

unsigned map_read(unsigned offset,void *data,unsigned bytes)
{
    return read_at(map_file,offset,data,bytes);
}
