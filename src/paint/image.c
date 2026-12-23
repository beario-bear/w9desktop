/* Portable RGB image model. No display dependencies. */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "image.h"
extern char *malloc();
extern void free();
extern long strtol();
void wi_free(im)
WImage *im;
{
    if(im->rgb) free((char *)im->rgb);
    memset((char *)im,0,sizeof(*im));
}
int wi_allocate(im,w,h,format)
WImage *im;
int w,h;
char *format;
{
    if(w<1||h<1||w>WV_MAXSIDE||h>WV_MAXSIDE||(long)w*h>WV_MAXPIX) return -1;
    im->rgb=(unsigned char *)malloc((long)w*h*3L);
    if(!im->rgb) return -1;
    im->w=w; im->h=h; strcpy(im->format,format); return 0;
}
/* X11 byte-array XBM: a C text file, least-significant bit first.
 * Ignore trailing row padding; no X server or Xlib dependency. */
static int xbm(fp,im)
FILE *fp;
WImage *im;
{
    char line[1024],name[256],num[64],*p,*q;
    int w=0,h=0,v,c,i,j,k,n,found=0,ischar=0;
    long value;
    unsigned char *d;
    rewind(fp);
    while(fgets(line,sizeof(line),fp)) {
        if(sscanf(line," #define %255s %d",name,&v)==2) {
            n=strlen(name);
            if(n>=6&&!strcmp(name+n-6,"_width")) w=v;
            if(n>=7&&!strcmp(name+n-7,"_height")) h=v;
        }
        if(strstr(line,"char")&&strstr(line,"_bits")) ischar=1;
        if(ischar&&(p=strchr(line,'{'))!=0) {
            /* Return to the byte after '{', even on the declaration line. */
            if(fseek(fp,-(long)strlen(p+1),1)) return -1;
            found=1; break;
        }
    }
    if(!found||wi_allocate(im,w,h,"XBM")) return -1;
    d=im->rgb;
    for(j=0;j<h;j++) for(i=0;i<w;i+=8) {
        do c=getc(fp); while(c!=EOF&&(isspace(c)||c==','));
        n=0;
        while(c!=EOF&&isalnum(c)&&n<63) { num[n++]=c; c=getc(fp); }
        num[n]=0; if(c!=EOF) ungetc(c,fp);
        if(!n) return -1;
        value=strtol(num,&q,0);
        if(*q||value<0||value>255) return -1;
        for(k=0;k<8&&i+k<w;k++) {
            v=value&(1<<k)?0:255;
            *d++=v; *d++=v; *d++=v;
        }
    }
    return 0;
}
static int ppm(fp,im)
FILE *fp; WImage *im;
{
 int w,h,m,c;long n;
 if(fscanf(fp,"P6 %d %d %d",&w,&h,&m)!=3||m!=255)return -1;
 c=getc(fp);if(c==EOF||!isspace(c))return -1;
 if(wi_allocate(im,w,h,"PPM"))return -1;
 n=3L*w*h;return fread((char *)im->rgb,1,n,fp)==n?0:-1;
}
int wi_open(path,im,msg)
char *path,*msg;
WImage *im;
{
    FILE *fp;
    unsigned char head[6];
    WImage tmp;
    int n,r;
    memset((char *)&tmp,0,sizeof(tmp));
    fp=fopen(path,"rb");
    if(!fp) { strcpy(msg,"Cannot open file"); return -1; }
    n=fread((char *)head,1,6,fp);
    rewind(fp);
    if(n==6&&(!memcmp(head,"GIF87a",6)||!memcmp(head,"GIF89a",6))) r=wi_gif(fp,&tmp);
    else if(n>=2&&head[0]==255&&head[1]==216) r=wi_jpeg(fp,&tmp);
    else if(n>=2&&head[0]=='P'&&head[1]=='6') r=ppm(fp,&tmp);
    else r=xbm(fp,&tmp);
    fclose(fp);
    if(r) { wi_free(&tmp); strcpy(msg,"Unreadable, unsupported or oversized image"); return -1; }
    wi_free(im); *im=tmp; msg[0]=0; return 0;
}
