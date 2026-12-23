#ifndef WV_IMAGE_H
#define WV_IMAGE_H
#define WV_MAXPIX 2097152L
#define WV_MAXSIDE 4096
typedef struct {
    int w,h;
    unsigned char *rgb;
    char format[8];
} WImage;
void wi_free();
int wi_allocate();
int wi_open();
int wi_jpeg();
int wi_gif();
#endif
