#include "archaic.h"
/* RGB565 framebuffer: enough precision for the W9 256-color display,
 * half the storage of generic Archaic's 32-bit pixels. */
typedef unsigned short FBPIX;
#define FB_WHITE 0xffff
#define FB_BLACK 0
#define FB_PACK(r,g,b) ((FBPIX)(((r)&248)<<8 | ((g)&252)<<3 | ((b)>>3)))
#define FB_RGB(v) (((unsigned int)((v)&0xf800)<<8) | ((unsigned int)((v)&0xe000)<<3) | ((unsigned int)((v)&0x07e0)<<5) | ((unsigned int)((v)&0x0600)>>1) | ((unsigned int)((v)&0x001f)<<3) | ((unsigned int)((v)&0x001c)>>2))
extern FBPIX *fb;
extern int fbw, fbh;
extern int fbx0,fby0,fbx1,fby1;
int fb_size P((int w,int h));
int fb_reserve P((long n));
void fb_done P((void));
int fb_geom P((char *g,int *w,int *h,int *x,int *y));
int fb_shot P((char *file));
