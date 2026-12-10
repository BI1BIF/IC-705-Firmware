#ifndef APRS_MAP_MARKER_H
#define APRS_MAP_MARKER_H

/* A north-up triangle. Position ambiguity uses an outline. */
static inline unsigned map_marker_pixel(int x,int y,unsigned ambiguous)
{
    int edge=(y+4)/2;
    int distance=x<0 ? -x : x;
    return distance<=edge && (!ambiguous || distance==edge || y==4);
}

#endif
