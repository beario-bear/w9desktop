/* Runtime reader for the fixed-cell HP raster format shipped on HP-UX 7.
 * No HP bitmap data is included in the sources. Only ASCII is exposed.
 * Header/offset/count/stride validated before allocation. */
#ifndef W9FONT_H
#define W9FONT_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define W9FS 6
#define W9F_DEFAULT 2
#define W9F_BOLD 1
#define W9F_ITALIC 2
#define W9F_UNDER 4
typedef struct {int w,h,stride,n;unsigned char map[256];unsigned char *bits;int synth;} W9Font;
static int w9fw[W9FS]={6,7,8,10,12,18};
static int w9fh[W9FS]={8,10,16,20,20,30};
static char *w9fp[W9FS]={"6x8/lp.8U","7x10/lp.8U","8x16/lp.8U","10x20/lp.8U","12x20/cour.0U","18x30/pica.8U"};
static W9Font w9fc[W9FS][4];
static int w9f16(b) unsigned char *b;{return b[0]*256+b[1];}
static int w9f_load(f,path,w,h) W9Font *f;char *path;int w,h;{
 unsigned char b[64];int n,s,i;FILE *fp;
 if(!(fp=fopen(path,"rb")))return 0;
 if(fread(b,1,64,fp)!=64||w9f16(b)!=0x4da7||w9f16(b+2)!=0xeee8||w9f16(b+4)!=0||w9f16(b+6)!=320||b[10]!=w||b[11]!=h)goto bad;
 n=w9f16(b+12);s=w9f16(b+14);
 if(n<95||n>256||s!=((w+7)/8)*h||fread(f->map,1,256,fp)!=256)goto bad;
 for(i=32;i<127;i++)if(f->map[i]>=n)goto bad;
 f->bits=(unsigned char *)malloc(n*s);if(!f->bits)goto bad;
 if(fread(f->bits,s,n,fp)!=n){free(f->bits);f->bits=0;goto bad;}
 f->w=w;f->h=h;f->stride=s;f->n=n;fclose(fp);return 1;
bad: fclose(fp);return 0;
}
static W9Font *w9font(size,style) int size,style;{
 W9Font *f;char p[128],*q=0;int st=style&3;
 if(size<0||size>=W9FS)size=W9F_DEFAULT;
 f=&w9fc[size][st];if(f->bits)return f;
 if(size==2&&st==1)q="8x16/lp.b.8U";
 if(size==2&&st==2)q="8x16/lp.i.8U";
 if(size==3&&st==1)q="10x20/lp.b.8U";
 if(size==4&&st==1)q="12x20/cour.b.0U";
 if(q){sprintf(p,"/usr/lib/raster/%s",q);if(w9f_load(f,p,w9fw[size],w9fh[size]))return f;}
 sprintf(p,"/usr/lib/raster/%s",w9fp[size]);
 if(w9f_load(f,p,w9fw[size],w9fh[size])){f->synth=st;return f;}
 return 0;
}
static int w9fbit(f,ch,x,y) W9Font *f;int ch,x,y;{
 unsigned char *b;int xx,k;
 if(!f||y<0||y>=f->h||x<0||x>=f->w)return 0;
 if(ch<32||ch>126)ch='?';k=f->map[ch];b=f->bits+k*f->stride+y*((f->w+7)/8);
 xx=x-((f->synth&W9F_ITALIC)?(f->h-1-y)/6:0);
 if(xx<0||xx>=f->w)return 0;
 if(b[xx/8]&(128>>(xx%8)))return 1;
 if((f->synth&W9F_BOLD)&&xx>0){xx--;return (b[xx/8]&(128>>(xx%8)))!=0;}
 return 0;
}
static int w9f_test(){int i,j,x,y,n,ok=1;W9Font *f;
 for(i=0;i<W9FS;i++)for(j=0;j<3;j++){f=w9font(i,j);if(!f){printf("Font %d/%d unavailable\n",i,j);ok=0;continue;}n=0;for(y=0;y<f->h;y++)for(x=0;x<f->w;x++)n+=w9fbit(f,'A',x,y);printf("%dx%d style %d A pixels %d\n",f->w,f->h,j,n);if(n<4)ok=0;}
 return ok?0:1;
}
#endif
