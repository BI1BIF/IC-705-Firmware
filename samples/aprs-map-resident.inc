/* Included in the verified resident iGate loader, which owns image lifetime. */
static unsigned map_popup_pending(void)
{
    return net_loaded_aprs && net_loaded_aprs[NET_RF_POPUP_OWNED] &&
        *(volatile const uint8_t *)0x203807dd == 13 &&
        *(volatile const uint8_t *)0x203807de == 0;
}

#ifdef NET_APRS_QUICK_MAP_ENTRY
static unsigned load(void);

static unsigned net_loader_map_home(void)
{
    return load() && ((unsigned (*)(void))(image+NET_MAP_LIVE_OPEN_HOME))();
}

#ifdef NET_APRS_MAP_FOREGROUND
static unsigned net_loader_map_foreground(void)
{
    return image && ((unsigned (*)(void))(image+NET_MAP_PANEL_VISIBLE))() == 2;
}
#endif

static void map_install_quick(void)
{
    if (!net_loaded_aprs) return;
    *(unsigned (**)(void))(net_loaded_aprs+NET_APRS_QUICK_MAP_ENTRY)=net_loader_map_home;
#ifdef NET_APRS_MAP_FOREGROUND
    *(unsigned (**)(void))(net_loaded_aprs+NET_APRS_MAP_FOREGROUND)=net_loader_map_foreground;
#endif
}
#endif

unsigned net_loader_map_frame(unsigned exclusive)
{
    return image ? ((unsigned (*)(unsigned))(image+NET_MAP_DRAW_NATIVE))(exclusive) : 0;
}

unsigned map_host_encoder(unsigned knob)
{
    return image ? ((unsigned (*)(unsigned))(image+NET_MAP_HOST_ENCODER))(knob) : 0;
}

unsigned net_loader_map_touch(void)
{
    if (!image) return 0;
    const volatile uint8_t *sample=(const volatile uint8_t *)0x203e1f23;
    unsigned x=sample[1]*256u+sample[2], y=sample[3]*256u+sample[4];
    unsigned down=!sample[0] && (x|y) && x!=9999 && x<480 && y<272;
    return ((unsigned (*)(unsigned,unsigned,unsigned))(image+NET_MAP_PANEL_TOUCH))(down,x,y);
}

unsigned net_loader_map_key(void)
{
    if (!image || *(volatile const uint8_t *)0x20380431 != 9 ||
        ((unsigned (*)(void))(image+NET_MAP_PANEL_VISIBLE))() != 2) return 0;
    ((void (*)(void))(image+NET_MAP_PANEL_LEAVE))();
    return 1;
}
