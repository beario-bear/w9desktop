#ifndef CLOCKFACE_H
#define CLOCKFACE_H
typedef struct {
    unsigned char *pixels;
    int w,h,cx,cy,r;
    int left,top,right,bottom;
} Canvas;
typedef struct {
    int bg,face,ink,hour,minute,second;
} ClockColors;
void cf_init();
void cf_point();
void cf_face();
void cf_hands();
#endif
