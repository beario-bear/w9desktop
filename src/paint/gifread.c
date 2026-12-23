/* Local-file adapter for Archaic's unmodified first-frame GIF decoder.
 * Archaic is Apache-2.0 licensed; see Archaic.LICENSE. */
#include <stdio.h>
#include <string.h>
#include "archaic.h"
#include "image.h"
extern char *malloc();
extern void free();
unsigned char *http_p,*http_e;
static int rows;
int http_more() { return -1; }
void pic_rows(im,y,n)
Image *im;
int y,n;
{
    rows+=n;
}
void pic_fill(p,n,c)
unsigned char *p;
long n;
int c;
{
    memset((char *)p,c,n);
}
static int le(p)
unsigned char *p;
{ return p[0]+256*p[1]; }
/* Reject invalid geometry and incomplete subblock sequences before passing
 * the file to the browser decoder. Only first frame is displayed. */
static int inspect(p,n,h)
unsigned char *p;
long n;
int *h;
{
    unsigned char *q=p,*end=p+n;
    int w,ht,l,t,iw,ih,flags,k;
    if(n<13) return -1;
    w=le(p+6); ht=le(p+8);
    if(w<1||ht<1||w>MAXW||w>WV_MAXSIDE||ht>WV_MAXSIDE||(long)w*ht>WV_MAXPIX) return -1;
    flags=p[10]; q=p+13;
    if(flags&128) { k=3*(2<<(flags&7)); if(end-q<k) return -1; q+=k; }
    while(q<end&&*q=='!') {
        q++; if(q>=end) return -1; q++;
        do { if(q>=end) return -1; k= *q++; if(end-q<k) return -1; q+=k; } while(k);
    }
    if(end-q<10||*q++!=',') return -1;
    l=le(q); t=le(q+2); iw=le(q+4); ih=le(q+6); k=q[8]; q+=9;
    if(iw<1||ih<1||l+iw>w||t+ih>ht||(!(flags&128)&&!(k&128))) return -1;
    if(k&128) { k=3*(2<<(k&7)); if(end-q<k) return -1; q+=k; }
    if(q>=end||*q<2||*q>8) return -1;
    q++;
    do { if(q>=end) return -1; k= *q++; if(end-q<k) return -1; q+=k; } while(k);
    *h=ih; return 0;
}
int wi_gif(fp,out)
FILE *fp;
WImage *out;
{
    Image im;
    unsigned char *data,*d,*s,*p;
    long n,i;
    int r,h;
    memset((char *)&im,0,sizeof(im));
    if(fseek(fp,0L,2)) return -1;
    n=ftell(fp);
    if(n<13||n>8388608L||fseek(fp,0L,0)) return -1;
    data=(unsigned char *)malloc(n);
    if(!data) return -1;
    if(fread((char *)data,1,n,fp)!=n||inspect(data,n,&h)) {
        free((char *)data); return -1;
    }
    http_p=data+2; http_e=data+n;
    im.depth=8; rows=0;
    r=gif_load(&im);
    free((char *)data); http_p=http_e=0;
    if(r||rows!=h||!im.bits||!im.pal||wi_allocate(out,im.w,im.h,"GIF")) r= -1;
    else {
        d=out->rgb; s=im.bits;
        for(i=0;i<(long)im.w*im.h;i++) {
            p=im.pal+3*(int)*s++;
            *d++= *p++; *d++= *p++; *d++= *p;
        }
        r=0;
    }
    if(im.bits) free((char *)im.bits);
    if(im.pal) free((char *)im.pal);
    return r;
}
