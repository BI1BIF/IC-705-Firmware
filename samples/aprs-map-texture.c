#include "aprs-map-texture.h"
#include "aprs-map-control.h"
#include "map.h"

enum {
    VG_RGB565 = 3, VG_MATRIX_MODE = 0x1100, VG_QUALITY = 0x1102,
    VG_IMAGE_MODE = 0x1105, VG_IMAGE_MATRIX = 0x1401, VG_IMAGE_NORMAL = 0x1f00,
    SCREEN_W = 480, SCREEN_H = 272
};
extern unsigned map_generation;
extern unsigned vg_create(int, int, int, int), vg_get_error(void);
extern int vg_get_i(unsigned);
extern void vg_finish(void), vg_destroy(unsigned), vg_set_i(unsigned, int), vg_draw(unsigned);
extern void vg_upload(unsigned, const void *, int, int, int, int, int, int);
extern void vg_load_matrix(const float *), vg_get_matrix(float *);
extern void map_native_pixels(const uint16_t *,int,unsigned,int,int,int,int);
extern unsigned map_egl_display(void),map_egl_context(void),map_egl_surface(unsigned);
extern unsigned map_egl_current(unsigned,unsigned,unsigned,unsigned);

static unsigned texture, view_width, view_height, generation, uploaded, upload_failed;
static unsigned owner_display,owner_context,owner_draw,owner_read;

unsigned map_texture_close(void)
{
    if (!texture) return 1;
    unsigned context=map_egl_context(),display=0,draw=0,read=0;
    unsigned switched=context!=owner_context;
    if (switched) {
        display=map_egl_display();draw=map_egl_surface(0x3059);read=map_egl_surface(0x305a);
        if (!map_egl_current(owner_display,owner_draw,owner_read,owner_context)) return 0;
    }
    vg_finish();
    vg_get_error();
    vg_destroy(texture);
    vg_finish();
    /* OpenVG objects belong to the creating context; failed destruction must
       retain the handle so a later cleanup can retry instead of leaking it. */
    unsigned closed=vg_get_error()==0;
    if (closed) texture=owner_display=owner_context=owner_draw=owner_read=0;
    unsigned restored=!switched || map_egl_current(display,draw,read,context);
    return closed && restored;
}

unsigned map_texture_open(unsigned width, unsigned height)
{
    unsigned full = width == MAP_WIDTH && height == MAP_HEIGHT;
    if (!full && (width != MAP_POPUP_SIZE || height != MAP_POPUP_SIZE)) return 0;
    if ((view_width != width || view_height != height) && !map_texture_close()) return 0;
    if (!full) {
        vg_get_error();
        if (!texture) {
            texture=vg_create(VG_RGB565,width,height,1);
            if (texture) {
                owner_display=map_egl_display();owner_context=map_egl_context();
                owner_draw=map_egl_surface(0x3059);owner_read=map_egl_surface(0x305a);
            }
        }
        if (vg_get_error() || !texture) { map_texture_close(); return 0; }
    }
    view_width = width;
    view_height = height;
    uploaded = 0;
    upload_failed = 0;
    generation = map_generation;
    return 1;
}

void map_blit(const uint16_t *pixels, unsigned width, unsigned row, unsigned rows)
{
    unsigned full = width == MAP_WIDTH;
    if ((!full && !texture) || width != view_width || row >= view_height || !rows || rows > MAP_ROWS ||
        rows > view_height - row)
        return;
    if (generation != map_generation) {
        generation = map_generation;
        uploaded = 0;
        upload_failed = 0;
    }
    if (row != uploaded || upload_failed) return;

    uintptr_t end = (uintptr_t)(pixels + width * rows);
    for (uintptr_t address = (uintptr_t)pixels & ~(uintptr_t)31; address < end; address += 32)
        __asm__ volatile("mcr p15,0,%0,c7,c10,1" :: "r"(address) : "memory");
    __asm__ volatile("dsb sy" ::: "memory");
    vg_get_error();
    if (full)
        map_native_pixels(pixels+(rows-1)*width,-(int)(width*2),VG_RGB565,
                          0,SCREEN_H-row-rows,width,rows);
    else vg_upload(texture,pixels,width*2,VG_RGB565,0,row,width,rows);
    /* The map worker can reuse this band as soon as map_blit returns. */
    vg_finish();
    upload_failed = vg_get_error() != 0;
    if (!upload_failed) uploaded += rows;
}

unsigned map_texture_draw(unsigned left, unsigned top)
{
    if (generation != map_generation || uploaded != view_height ||
        left > SCREEN_W - view_width || top > SCREEN_H - view_height)
        return 0;
    if (view_width == MAP_WIDTH) return !upload_failed;
    if (!texture) return 0;

    vg_get_error();
    int mode = vg_get_i(VG_MATRIX_MODE);
    int image = vg_get_i(VG_IMAGE_MODE);
    int quality = vg_get_i(VG_QUALITY);
    float previous[9];
    const float transform[9] = {1,0,0, 0,-1,0, left,SCREEN_H - top,1};
    vg_set_i(VG_MATRIX_MODE, VG_IMAGE_MATRIX);
    vg_get_matrix(previous);
    vg_set_i(VG_IMAGE_MODE, VG_IMAGE_NORMAL);
    vg_set_i(VG_QUALITY, 1);
    vg_load_matrix(transform);
    vg_draw(texture);
    vg_finish();
    vg_load_matrix(previous);
    vg_set_i(VG_QUALITY, quality);
    vg_set_i(VG_IMAGE_MODE, image);
    vg_set_i(VG_MATRIX_MODE, mode);
    return !vg_get_error();
}
