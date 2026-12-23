#include "w9wait.h"
/* W9 Paint - HP Windows/9000 image viewer. Native window and
 * filename field reuse WEdit; RGB palette rendering derived from Archaic.
 * Live preview uses a saved indexed raster and one RGB undo snapshot. */
#include <stdio.h>
extern int abs();
#include <string.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/time.h>
#include <starbase.c.h>
#include <window.h>
#include "w9files.h"
#include <signal.h>
#include "wtextarea.h"
#include "image.h"
#include "paintops.h"
#include "w9reg.h"
#include "w9font.h"
static int textsize=W9F_DEFAULT;
#define CW WTA_CW
#define CH WTA_CH
static int W=680,H=470,RW,RH,colors,black,white,chrome;
static int gd= -1,wd= -1,wmfd= -1,font= -1,alive=1,debug,redraw_needed=1;
static int mode,menu,fit=1,panx,pany,dx,dy,dw,dh,fx,fy,fw;
static int rx,ry,rw,rh,cachew,cacheh,cachex,cachey,cachefit= -1;
static unsigned char *raster,*undo_rgb,*preview;
static long undo_size,preview_size;
static int undo_dirty,keep_canvas,ex,ey;
static void preview_update(),cancel_drag(),redraw();
static unsigned char mapped[32768],valid[32768];
static int rgb[256][3];
static TextArea field;
static W9Files selector;
static WImage im;
static char filename[256],notice[100];
static int tool,ink,dirty,drag,ax,ay,lx,ly,tx,ty,fmt,pending;
static unsigned long inks[]={0L,0xffffffL,0xb03030L,0x0055bbL,0x228833L,0xffcc00L,0xa040a0L,0x00aaaaL,0x804020L,0xff8800L,0x777777L,0xffaabbL};
static char *tools[]={"Freehand","Line","Rectangle","Filled rect","Ellipse","Filled oval","Text","Circle","Filled circle"};
static char *formats[]={"GIF","JPEG","PPM","XBM"};
static int min(),max();
#define LEFT 120
#define TOP 32
#define RIGHT 22
#define BOTTOM 48

static void stop() { alive=0; }
static void setnotice(s)
char *s;
{ strncpy(notice,s,sizeof(notice)-1); notice[sizeof(notice)-1]=0; redraw_needed=1; }
static void rect(x,y,w,h,col)
int x,y,w,h,col;
{
    if(x<0) { w+=x; x=0; } if(y<0) { h+=y; y=0; }
    if(x+w>W) w=W-x; if(y+h>H) h=H-y;
    if(w<1||h<1) return;
    fill_color_index(gd,col);
    interior_style(gd,INT_SOLID,FALSE);
    dcrectangle(gd,x,y,x+w-1,y+h-1);
}
static void label(x,y,s,n,fg,bg)
int x,y,n,fg,bg;
char *s;
{
    if(x<0||y<0||y+CH>H) return;
    if(n>(W-x)/CW) n=(W-x)/CW;
    if(n<=0) return;
    fm_colors(gd,fg,bg);
    fm_write(gd,x,y,s,n,FALSE,TRUE);
}
static void str(x,y,s,fg,bg)
int x,y,fg,bg;
char *s;
{ label(x,y,s,strlen(s),fg,bg); }
static void box(x,y,w,h,bg)
int x,y,w,h,bg;
{
    rect(x,y,w,h,black);
    rect(x+1,y+1,w-2,h-2,bg);
}
static void button(x,y,w,s)
int x,y,w;
char *s;
{
    box(x,y,w,24,chrome);
    str(x+(w-strlen(s)*CW)/2,y+4,s,black,chrome);
}
static int inside(x,y,l,t,w,h)
int x,y,l,t,w,h;
{ return x>=l&&y>=t&&x<l+w&&y<t+h; }


/* Use existing desktop palette, never modify it. 5-bit RGB cache. */
static void palette()
{
    float cmap[256][3]; int i,j,n;
    inquire_color_table(gd,0,colors,cmap);
    for(i=0;i<colors;i++) for(j=0;j<3;j++) {
        n=(int)(cmap[i][j]*255.0+0.5);
        rgb[i][j]=n<0?0:n>255?255:n;
    }
    memset((char *)valid,0,sizeof(valid));
}
static int near(v)
unsigned long v;
{
    int r,g,b,i,dr,dg,db,best=0;
    long d,bd=0x7fffffffL;
    r=(v>>16)&255; g=(v>>8)&255; b=v&255;
    for(i=0;i<colors;i++) {
        dr=r-rgb[i][0]; dg=g-rgb[i][1]; db=b-rgb[i][2];
        d=(long)dr*dr*2+(long)dg*dg*4+(long)db*db;
        if(d<bd) { best=i; bd=d; if(!d) break; }
    }
    return best;
}
static int pixel(p)
unsigned char *p;
{
    int r=p[0]>>3,g=p[1]>>3,b=p[2]>>3,k=(r<<10)|(g<<5)|b;
    unsigned long v;
    if(!valid[k]) {
        v=((unsigned long)((r<<3)|(r>>2))<<16)|
          ((unsigned long)((g<<3)|(g>>2))<<8)|(unsigned long)((b<<3)|(b>>2));
        mapped[k]=near(v); valid[k]=1;
    }
    return mapped[k];
}
static void invalidate() { cachefit= -1; }
static int min(a,b) int a,b; { return a<b?a:b; }
static int max(a,b) int a,b; { return a>b?a:b; }
static void geometry()
{
    dw=min(W-24,560); dh=176; dx=(W-dw)/2; dy=(H-dh)/2;
    fx=dx+12; fy=dy+50; fw=dw-24; ta_view(&field,1,(fw-6)/CW);
}
static void image_draw()
{
    int vw=W-LEFT-RIGHT,vh=H-TOP-BOTTOM,i,j,sx,sy,k,col,v,e,n;
    int *a,*b,*tmp,*err;
    unsigned char *p,*d,*q,adjust[3];
    if(!im.rgb||vw<1||vh<1) return;
    if(fit) {
        rw=im.w; rh=im.h; panx=pany=0;
        if(rw>vw) { rh=max(1,(long)rh*vw/rw); rw=vw; }
        if(rh>vh) { rw=max(1,(long)rw*vh/rh); rh=vh; }
    } else {
        rw=min(vw,im.w); rh=min(vh,im.h);
        panx=max(0,min(panx,im.w-rw)); pany=max(0,min(pany,im.h-rh));
    }
    rx=LEFT+(vw-rw)/2; ry=TOP+(vh-rh)/2;
    if(cachefit!=fit||cachex!=panx||cachey!=pany||cachew!=rw||cacheh!=rh) {
        if(raster) free((char *)raster);
        raster=(unsigned char *)malloc((long)rw*rh);
        if(!raster) { setnotice("Not enough display memory"); return; }
        /* Floyd-Steinberg error diffusion in the displayed raster only.
         * Two padded scanlines of error; preserve the source RGB buffer.
         * Fall back to nearest colour if temporary memory is unavailable. */
        d=raster; n=(rw+2)*3;
        err=drag?(int *)0:(int *)malloc((long)n*2*sizeof(int));
        a=err; b=err?err+n:(int *)0;
        if(err) memset((char *)err,0,(long)n*2*sizeof(int));
        for(j=0;j<rh;j++) {
            sy=fit?(long)j*im.h/rh:j+pany;
            p=im.rgb+(long)sy*im.w*3L;
            for(i=0;i<rw;i++) {
                sx=fit?(long)i*im.w/rw:i+panx;
                q=p+3L*sx;
                if(!err) { *d++=pixel(q); continue; }
                for(k=0;k<3;k++) {
                    v=q[k]+a[(i+1)*3+k]/16;
                    adjust[k]=v<0?0:v>255?255:v;
                }
                col=pixel(adjust); *d++=col;
                for(k=0;k<3;k++) {
                    e=(int)adjust[k]-rgb[col][k];
                    a[(i+2)*3+k]+=7*e;
                    b[i*3+k]+=3*e;
                    b[(i+1)*3+k]+=5*e;
                    b[(i+2)*3+k]+=e;
                }
            }
            if(err) {
                tmp=a; a=b; b=tmp;
                memset((char *)b,0,(long)n*sizeof(int));
            }
        }
        if(err) free((char *)err);
        cachefit=fit; cachex=panx; cachey=pany; cachew=rw; cacheh=rh;
    }
    dcblock_write(gd,rx,ry,rw,rh,raster,FALSE);
}
/* Use the saved, dithered display for unchanged pixels. Only transfer the
 * affected rectangle; no clear, window chrome redraw or error diffusion
 * occurs during a drag. The RGB image itself is the live working copy. */
static void preview_update(x,y,u,v)
int x,y,u,v;
{
 int i,j,l,t,r,b,w,h,sx,sy,rows,n,col;
 unsigned char *p,*q,*d;
 long need,off;
 if(!raster||!undo_rgb||!im.rgb||rw<1||rh<1)return;
 x=max(0,x);y=max(0,y);u=min(im.w-1,u);v=min(im.h-1,v);
 if(x>u||y>v)return;
 if(fit){
  l=((long)x*rw+im.w-1)/im.w;t=((long)y*rh+im.h-1)/im.h;
  r=((long)(u+1)*rw+im.w-1)/im.w-1;b=((long)(v+1)*rh+im.h-1)/im.h-1;
 }else{l=x-panx;t=y-pany;r=u-panx;b=v-pany;}
 l=max(0,l);t=max(0,t);r=min(rw-1,r);b=min(rh-1,b);
 if(l>r||t>b)return;
 w=r-l+1;h=b-t+1;need=(long)w*h;
 if(need>preview_size){
  p=(unsigned char *)malloc(need);
  if(p){if(preview)free((char *)preview);preview=p;preview_size=need;}
 }
 if(preview_size<w)return;
 rows=min(h,preview_size/w);col=near(inks[ink]);
 for(j=t;j<=b;j+=rows){
  n=min(rows,b-j+1);d=preview;
  for(sy=j;sy<j+n;sy++){
   off=fit?(long)sy*im.h/rh:sy+pany;
   for(i=l;i<=r;i++){
    sx=fit?(long)i*im.w/rw:i+panx;
    p=im.rgb+3L*(off*im.w+sx);q=undo_rgb+3L*(off*im.w+sx);
    *d++=(p[0]!=q[0]||p[1]!=q[1]||p[2]!=q[2])?col:raster[(long)sy*rw+i];
   }
  }
  dcblock_write(gd,rx+l,ry+j,w,n,preview,FALSE);
 }
 make_picture_current(gd);
}
static void discard_undo()
{
 if(undo_rgb)free((char *)undo_rgb);
 undo_rgb=0;undo_size=0;
}
static int snapshot()
{
 unsigned char *p;long n=3L*im.w*im.h;
 if(!im.rgb)return 0;
 /* Reserve at least one scanline; larger preview rectangles can use strips. */
 if(preview_size<rw){
  p=(unsigned char *)malloc((long)rw);
  if(!p){setnotice("Not enough preview memory; image unchanged");return 0;}
  if(preview)free((char *)preview);preview=p;preview_size=rw;
 }
 if(!undo_rgb||undo_size!=n){
  p=(unsigned char *)malloc(n);
  if(!p){setnotice("Not enough memory for undo; image unchanged");return 0;}
  discard_undo();undo_rgb=p;undo_size=n;
 }
 memcpy((char *)undo_rgb,(char *)im.rgb,n);undo_dirty=dirty;
 return 1;
}
static int open_image(name)
char *name;
{
    char title[96],*base;
    if(strlen(name)>=sizeof(filename)){strcpy(notice,"Path name too long");return -1;}
    if(wi_open(name,&im,notice)) return -1;
    discard_undo(); strcpy(filename,name); dirty=0; mode=menu=0; panx=pany=0; fit=1; invalidate();
    base=strrchr(name,'/'); base=base?base+1:name;
    sprintf(title,"W9 Paint - %.75s",base);
    wsetlabel(gd,title);
    if(debug) { printf("opened %s %dx%d %s\n",im.format,im.w,im.h,name); fflush(stdout); }
    redraw_needed=1; return 0;
}
static void title()
{
 char b[96],*p=strrchr(filename,'/');p=p?p+1:filename;
 sprintf(b,"W9 Paint - %.68s%s",*p?p:"Untitled",dirty?" *":"");wsetlabel(gd,b);
}
static void changed(){if(!dirty){dirty=1;title();}invalidate();redraw_needed=1;}
static void undo()
{
 if(!undo_rgb||!im.rgb){setnotice("Nothing to undo");return;}
 memcpy((char *)im.rgb,(char *)undo_rgb,undo_size);
 dirty=undo_dirty;discard_undo();title();invalidate();setnotice("Undone");
 keep_canvas=1;
}
static void newimage(w,h)
int w,h;
{
 WImage t;memset((char *)&t,0,sizeof(t));
 if(wi_allocate(&t,w,h,"RGB")){setnotice("Invalid size or insufficient memory");return;}
 memset((char *)t.rgb,255,3L*w*h);wi_free(&im);discard_undo();im=t;filename[0]=0;
 fit=1;panx=pany=0;mode=0;dirty=1;invalidate();title();setnotice("");
}
static void begin(m)
int m;
{
 char s[256];
 mode=m;menu=0;setnotice("");ta_clear(&field);
 if(m==1)strcpy(s,filename);
 else if(m==2){if(filename[0])sprintf(s,"%.240s.%s",filename,fmt==0?"gif":fmt==1?"jpg":fmt==2?"ppm":"xbm");else strcpy(s,"untitled.gif");}
 else if(m==5)strcpy(s,"640x480");else s[0]=0;
 if(m==1||m==2){wf_start(&selector,m==2,s,"*",sizeof(filename));if(m==2){selector.extra=1;selector.choice=fmt;}return;}
 ta_insert(&field,s,strlen(s));ta_all(&field);
}
static void request(m)
int m;
{
 if(dirty){pending=m;mode=4;menu=0;setnotice("");}
 else if(m==6)alive=0;else begin(m);
}
static void accept()
{
 char name[256];int n,w,h,fd,r;FILE *f;
 if(mode==4){if(pending==6)alive=0;else begin(pending);return;}
 if(mode==1||mode==2){strcpy(name,selector.path);if(mode==2)fmt=selector.choice;}else {n=ta_read(&field,0,name,255);name[n]=0;}
 if(!*name){setnotice("Enter a value");return;}
 if(mode==1){open_image(name);title();return;}
 if(mode==3){if(!snapshot())return;wp_text_size(&im,tx,ty,name,inks[ink],textsize);mode=0;changed();setnotice("");return;}
 if(mode==5){if(sscanf(name,"%dx%d",&w,&h)!=2){setnotice("Enter WIDTHxHEIGHT");return;}newimage(w,h);return;}
 if(mode==2){
  if(!im.rgb){setnotice("No image");return;}
  fd=open(name,O_WRONLY|O_CREAT|O_EXCL,0666);
  if(fd<0){setnotice("Cannot create (exists? use a new name)");return;}
  f=fdopen(fd,"wb");if(!f){close(fd);unlink(name);setnotice("Cannot create stream");return;}
  r=wp_save(f,&im,fmt);if(fclose(f))r= -1;
  if(r){unlink(name);setnotice("Export failed");return;}
  strcpy(filename,name);dirty=0;if(undo_rgb)undo_dirty=1;mode=0;title();setnotice("Exported successfully");
  if(debug){printf("saved %s %s\n",formats[fmt],name);fflush(stdout);}
 }
}
static void selectresult(r) int r;{
 if(r<0){mode=menu=0;setnotice("");}else if(r>0){accept();if(mode==1||mode==2){strncpy(selector.message,notice,79);selector.message[79]=0;}}
 redraw_needed=1;
}
static void dialog()
{
 int i;
 if(mode==1||mode==2){wf_draw(&selector,gd,W,H,black,white,chrome);return;}
 box(dx,dy,dw,dh,chrome);rect(dx+1,dy+1,dw-2,24,black);
 str(dx+8,dy+5,mode==1?"Open image":mode==2?"Save As":mode==3?"Text markup":mode==5?"New image":"Unsaved changes",white,black);
 if(mode==4){str(dx+12,dy+40,"Discard unsaved changes?",black,chrome);button(dx+12,dy+112,96,"Discard");button(dx+120,dy+112,96,"Cancel");return;}
 str(dx+12,dy+30,mode==3?"Enter text:":mode==5?"Canvas size (WIDTHxHEIGHT):":"Filename:",black,chrome);
 box(fx,fy,fw,22,white);wta_draw(&field,gd,fx+3,fy+3,W,H,black,white,1);
 if(mode==3){char sz[40];sprintf(sz,"Text size: %dx%d",w9fw[textsize],w9fh[textsize]);str(dx+12,dy+80,sz,black,chrome);button(dx+192,dy+76,42,"-");button(dx+238,dy+76,42,"+");}
 if(mode==2)for(i=0;i<4;i++){box(dx+12+i*76,dy+80,70,24,i==fmt?black:white);str(dx+20+i*76,dy+84,formats[i],i==fmt?white:black,i==fmt?black:white);}
 button(dx+12,dy+112,96,mode==1?"Open":mode==2?"Export":"OK");button(dx+120,dy+112,96,"Cancel");
 if(notice[0])label(dx+12,dy+dh-20,notice,min(strlen(notice),(dw-24)/CW),black,chrome);
}
static void scrollbars()
{
 int vw=W-LEFT-RIGHT,vh=H-TOP-BOTTOM,n,p;
 if(!im.rgb||fit)return;
 box(LEFT,H-BOTTOM,vw,18,chrome);
 box(W-RIGHT,TOP,18,vh,chrome);
 if(im.w>rw){n=max(12,(long)vw*rw/im.w);p=(long)(vw-n)*panx/(im.w-rw);rect(LEFT+p,H-BOTTOM+2,n,14,black);}
 if(im.h>rh){n=max(12,(long)vh*rh/im.h);p=(long)(vh-n)*pany/(im.h-rh);rect(W-RIGHT+2,TOP+p,14,n,black);}
}
static void toolicon(i,x,y)
int i,x,y;
{
 WImage a;unsigned char pix[24*20*3],out[24*20];int k,bg,fg;
 unsigned long c=0xffffffL;
 a.w=24;a.h=20;a.rgb=pix;memset((char *)pix,0,sizeof(pix));
 bg=(i==tool)?black:white;fg=(i==tool)?white:black;
 if(i==0){wp_line(&a,3,15,8,5,c);wp_line(&a,8,5,13,12,c);wp_line(&a,13,12,20,3,c);}
 else if(i==6)wp_text(&a,8,2,"T",c);
 else if(i==9){
  wp_line(&a,3,8,10,2,c);wp_line(&a,3,8,10,14,c);
  wp_line(&a,3,8,16,8,c);wp_line(&a,16,8,20,12,c);wp_line(&a,20,12,20,16,c);
  if(!undo_rgb)fg=chrome;
 }else if(i==7||i==8)wp_shape(&a,i==7?4:5,4,2,19,17,c);
 else wp_shape(&a,i,3,3,20,16,c);
 for(k=0;k<24*20;k++)out[k]=pix[k*3]?fg:bg;
 box(x,y,48,32,bg);dcblock_write(gd,x+12,y+6,24,20,out,FALSE);
}
static void redraw()
{
 char s[128];int i,x,y,bg;
 if(W<420||H<370){rect(0,0,W,H,white);str(8,8,"Enlarge W9 Paint window",black,white);}
 else {
 geometry();rect(0,0,W,26,chrome);rect(0,25,W,1,black);
 str(10,5,"File",black,chrome);str(80,5,fit?"Actual size (1)":"Fit (F)",black,chrome);
 rect(0,26,LEFT-4,H-49,chrome);
 for(i=0;i<10;i++)toolicon(i,7+(i%2)*52,34+(i/2)*35);
 str(7,211,tools[tool],black,chrome);
 for(i=0;i<12;i++){x=8+(i%4)*26;y=236+(i/4)*26;box(x,y,24,24,i==ink?black:white);rect(x+4,y+4,16,16,near(inks[i]));}
 str(9,320,"Colour:",black,chrome);rect(74,318,30,22,black);rect(76,320,26,18,near(inks[ink]));
 /* Repaint margins independently of the image: even expose events
  * must not blank the visible bitmap before its replacement arrives. */
 if(im.rgb){
  image_draw();
  rect(LEFT-4,26,W-LEFT+4,ry-26,white);
  rect(LEFT-4,ry,rx-LEFT+4,rh,white);
  rect(rx+rw,ry,W-rx-rw,rh,white);
  rect(LEFT-4,ry+rh,W-LEFT+4,H-23-ry-rh,white);
  if(drag)preview_update(0,0,im.w-1,im.h-1);scrollbars();
 }else{
  rect(LEFT-4,26,W-LEFT+4,H-49,white);
  str(LEFT+6,TOP+8,"File > New or Open",black,white);
 }
 rect(0,H-23,W,23,chrome);rect(0,H-23,W,1,black);
 if(im.rgb){sprintf(s,"%s %dx%d %s %s",im.format,im.w,im.h,fit?"Fit":"1:1",dirty?"Modified":"");if(!fit)sprintf(s+strlen(s)," %d,%d",panx,pany);str(8,H-19,s,black,chrome);}
 if(notice[0]&&!mode){rect(0,H-22,W,22,chrome);str(8,H-19,notice,black,chrome);}
 if(menu){box(4,25,184,98,chrome);str(10,29,"New...       Ctrl-N",black,chrome);str(10,53,"Open...      Ctrl-O",black,chrome);str(10,77,"Save As...   Ctrl-S",black,chrome);str(10,101,"Quit         Ctrl-Q",black,chrome);}
 if(mode)dialog();
 }
 make_picture_current(gd);redraw_needed=0;keep_canvas=0;
}
static void key(c,k)
int c,k;
{
 int m=0,b=0,extend=0;char ch;
 if(!wta_decode(c,k,&m,&b,&extend))return;
 if(mode==1||mode==2){if(m==WTA_BACKSPACE||m==WTA_DELETE)b=8;else if(m)return;selectresult(wf_key(&selector,b));return;}
 if(!m&&b==27){mode=menu=0;setnotice("");return;}
 if(mode){
  if(!m&&b==13){accept();return;}if(mode==4)return;
  setnotice("");if(!m){if(b==8)m=WTA_BACKSPACE;else if(b==127)m=WTA_DELETE;else if(b==1){ta_all(&field);return;}else if(b==2)m=WTA_HOME;else if(b==5)m=WTA_END;}
  if(m==WTA_BACKSPACE||m==WTA_DELETE)ta_delete(&field,m);
  else if(m==WTA_LEFT||m==WTA_RIGHT||m==WTA_HOME||m==WTA_END)ta_move(&field,m,extend);
  else if(!m&&b>=32&&b<=126){ch=b;ta_insert(&field,&ch,1);}ta_reveal(&field);return;
 }
 menu=0;
 if(!m&&b==15)request(1);else if(!m&&b==14)request(5);else if(!m&&b==19&&im.rgb)begin(2);else if(!m&&b==17)request(6);
 else if(!m&&b==26&&im.rgb)undo();
 else if(!m&&b>='2'&&b<='9')tool=b-'2';
 else if(!m&&b=='0')tool=8;
 else if(!m&&(b=='f'||b=='F'))fit=1;else if(!m&&b=='1')fit=0;
 else if(!fit){if(m==WTA_LEFT)panx-=32;else if(m==WTA_RIGHT)panx+=32;else if(m==WTA_UP)pany-=32;else if(m==WTA_DOWN)pany+=32;else if(m==WTA_PGUP)pany-=H-TOP-BOTTOM;else if(m==WTA_PGDN)pany+=H-TOP-BOTTOM;else if(m==WTA_HOME)panx=pany=0;}
}
static void source(x,y,u,v)
int x,y,*u,*v;
{
 x=max(0,min(x-rx,rw-1));y=max(0,min(y-ry,rh-1));
 *u=fit?(long)x*im.w/rw:x+panx;*v=fit?(long)y*im.h/rh:y+pany;
}
/* Constrain a circle to a square bounding box, including reverse drags. */
static void constrain(u,v)
int *u,*v;
{
 int sx=(*u<ax)? -1:1,sy=(*v<ay)? -1:1,d;
 if(tool!=7&&tool!=8)return;
 d=max(abs(*u-ax),abs(*v-ay));
 d=min(d,sx<0?ax:im.w-1-ax);d=min(d,sy<0?ay:im.h-1-ay);
 *u=ax+sx*d;*v=ay+sy*d;
}
static void restore(x,y,u,v)
int x,y,u,v;
{
 int j;long off,n;
 x=max(0,x);u=min(im.w-1,u);y=max(0,y);v=min(im.h-1,v);
 if(u<x||v<y)return;
 n=3L*(u-x+1);
 for(j=y;j<=v;j++){
  off=3L*((long)j*im.w+x);
  memcpy((char *)im.rgb+off,(char *)undo_rgb+off,n);
 }
}
static void cancel_drag()
{
 if(!drag)return;
 memcpy((char *)im.rgb,(char *)undo_rgb,undo_size);
 drag=0;discard_undo();redraw_needed=1;keep_canvas=1;
}
static void motion(x,y,end)
int x,y,end;
{
 int u,v,l,t,r,b;
 if(!drag||!im.rgb||rw<1||rh<1)return;
 source(x,y,&u,&v);constrain(&u,&v);
 if(u!=ex||v!=ey){
  if(tool==0){
   wp_line(&im,ex,ey,u,v,inks[ink]);
   l=min(ex,u);t=min(ey,v);r=max(ex,u);b=max(ey,v);
  }else{
   restore(min(ax,ex),min(ay,ey),max(ax,ex),max(ay,ey));
   wp_shape(&im,tool==7?4:tool==8?5:tool,ax,ay,u,v,inks[ink]);
   l=min(ax,min(ex,u));t=min(ay,min(ey,v));
   r=max(ax,max(ex,u));b=max(ay,max(ey,v));
  }
  ex=u;ey=v;preview_update(l,t,r,b);
 }
 if(end){drag=0;changed();keep_canvas=1;}
}
static void click(x,y)
int x,y;
{
 int i,vw=W-LEFT-RIGHT,vh=H-TOP-BOTTOM;
 if(W<420||H<370)return;
 if(mode==1||mode==2){selectresult(wf_click(&selector,x,y));return;}
 if(mode){
  if(mode==3&&inside(x,y,dx+192,dy+76,88,24)){textsize=max(0,min(W9FS-1,textsize+(x>=dx+238?1:-1)));}
  else if(mode!=4&&inside(x,y,fx,fy,fw,22))ta_place(&field,0,max(0,(x-fx-3+CW/2)/CW),0);
  else if(mode==2&&y>=dy+80&&y<dy+104&&x>=dx+12&&x<dx+316){fmt=(x-dx-12)/76;}
  else if(inside(x,y,dx+12,dy+112,96,24))accept();
  else if(inside(x,y,dx+120,dy+112,96,24)){mode=0;setnotice("");}
  return;
 }
 if(y<26){if(x<60)menu=!menu;else if(x>=70&&x<230){fit=!fit;menu=0;}return;}
 if(menu){menu=0;if(inside(x,y,4,26,184,24))request(5);else if(inside(x,y,4,50,184,24))request(1);else if(inside(x,y,4,74,184,24)&&im.rgb)begin(2);else if(inside(x,y,4,98,184,24))request(6);return;}
 if(x<LEFT){
  if(x>=7&&x<111&&y>=34&&y<209){
   i=((y-34)/35)*2+(x-7)/52;if(i==9)undo();else tool=i;
  }else if(x>=8&&x<112&&y>=236&&y<314){i=((y-236)/26)*4+(x-8)/26;if(i<12)ink=i;}
  return;
 }
 if(!im.rgb)return;
 if(!fit&&inside(x,y,LEFT,H-BOTTOM,vw,18)){panx=(long)(x-LEFT)*max(0,im.w-rw)/max(1,vw-1);return;}
 if(!fit&&inside(x,y,W-RIGHT,TOP,18,vh)){pany=(long)(y-TOP)*max(0,im.h-rh)/max(1,vh-1);return;}
 if(inside(x,y,rx,ry,rw,rh)){
  source(x,y,&ax,&ay);lx=ax;ly=ay;
  if(tool==6){tx=ax;ty=ay;begin(3);}
  else if(snapshot()){
   drag=1;ex=ax;ey=ay;wp_dot(&im,ax,ay,inks[ink]);
   redraw_needed=0;preview_update(ax,ay,ax,ay);
  }
 }
}
static void packet(p)
struct event_code *p;
{
    int c=p->control_byte,k=p->data_byte,x,y,w,h,px,py,rw0,rh0;
    if(debug) { printf("event %x %d %d %d %d\n",c,k,p->event_byte,p->x,p->y); fflush(stdout); }
    if(c&K_EVENT) {
        switch(p->event_byte) {
        case K_DESTROY: alive=0; return;
        case K_REPAINT: case K_ICON_EXP: redraw_needed=1;keep_canvas=0;return;
        case K_SIZE_LR_CT:
            if(!wgetcoords(gd,&x,&y,&w,&h,&px,&py,&rw0,&rh0)&&w>0&&h>0&&w<=RW&&h<=RH) {
                cancel_drag();winput_conf(wd,K_TRACK,0);W=w; H=h; geometry(); ta_reveal(&field);redraw_needed=1;keep_canvas=0;
            }
            return;
        case K_MOUSE_MOVE: if(drag) motion(p->x,p->y,0); return;
        case K_USELECTED: case K_OVERFLOW: cancel_drag(); winput_conf(wd,K_TRACK,0); return;
        case K_BUTTON: break;
        default: return;
        }
    }
    if(k==K_BUTTON1&&(c&(K_EVENT|K_SPECIAL))) {
        if(c&K_UP) { if(drag) motion(p->x,p->y,1); winput_conf(wd,K_TRACK,0); }
        else { wtop(gd,TRUE); wselect(gd,TRUE); if(redraw_needed)redraw();redraw_needed=1;click(p->x,p->y); if(drag) winput_conf(wd,K_TRACK,1); }
    } else if(!(c&K_EVENT)){if(drag){cancel_drag();winput_conf(wd,K_TRACK,0);}redraw_needed=1;key(c,k);}
}
static int openwin()
{
    char wmname[128],name[40],path[128],driver[40];
    int wx,wy,ix,iy,sw,sh,depth,sfkh,flags;
    if(!getenv("WMDIR")) { fprintf(stderr,"Set WMDIR to the active Windows/9000 directory\n"); return -1; }
    wmpathmake("WMDIR","wm",wmname);
    if((wmfd=open(wmname,O_RDWR))<0||winit(wmfd)) return -1;
    wdfltpos(wmfd,5,&wx,&wy,&ix,&iy,name);
    wmpathmake("WMDIR",name,path);
    wgetscreen(wmfd,&sw,&sh,&depth,&colors,&sfkh);
    RW=sw-32; RH=sh-64;
    if(W>RW) W=RW; if(H>RH) H=RH;
    if(W<200||H<200) return -1;
    wx=(sw-W)/2; wy=(sh-H)/2;
    if(wcreate_graphics(wmfd,path,wx,wy,W,H,RW,RH,FALSE,TRUE)) return -1;
    wminquire(wmfd,"WMDRIVER",driver);
    if((gd=gopen(path,OUTDEV,driver,0))<0||winit(gd)) return -1;
    wautodestroy(gd,1); wrecover(gd,1);
    mapping_mode(gd,TRUE); clip_indicator(gd,CLIP_TO_RECT);
    if(colors<2) colors=2; if(colors>256) colors=256;
    palette(); black=near(0L); white=near(0xffffffL); chrome=near(0xddddddL);
    if(black==white) { black=0; white=1; chrome=1; }
    if(chrome==black) chrome=white;
    if(fm_load(gd,"/usr/lib/raster/8x16/lp.8U",&font)<0) return -1;
    wsetecho(gd,3,0,0,FALSE);
    if((wd=open(path,O_RDWR|O_NDELAY))<0||winit(wd)||wgskbd(wd,2)<0) return -1;
    flags=fcntl(wd,F_GETFL,0);
    if(flags<0||fcntl(wd,F_SETFL,flags|O_NDELAY)<0) return -1;
    wscroll_set(gd,SCROLLBAR_H|SCROLLBAR_V,SCROLLBAR_USERMODE);
    wtop(gd,TRUE); wselect(gd,TRUE);
    return 0;
}
static void closewin()
{
    if(wd>=0) close(wd);
    if(gd>=0) { if(font>=0) fm_remove(gd,font); wterminate(gd); gclose(gd); }
    if(wmfd>=0) close(wmfd);
}

int main(argc,argv)
int argc;
char **argv;
{
    struct event_code packets[25]; struct timeval tv;
    int n,i;
    if(argc>2||(argc>1&&strlen(argv[1])>255)) { fprintf(stderr,"usage: wpaint [filename]\n"); return 1; }
    if(ta_init(&field,255)) return 1;
    debug=getenv("WPAINT_DEBUG")!=0;
    signal(SIGINT,stop); signal(SIGTERM,stop); signal(SIGHUP,stop);
    if(openwin()<0) { perror("W9 Paint window setup"); closewin(); return 1; }
    wsetlabel(gd,"W9 Paint");
    if(argc>1) open_image(argv[1]); else { newimage(640,480); dirty=0; title(); }
    redraw();
    while(alive) {
        n=winput_read(wd,packets,25);
        for(i=0;i<n&&alive;i++) packet(&packets[i]);
        if(alive&&redraw_needed) redraw();
        if(alive)w9wait(wd,W9_IDLE,n);
    }
    closewin(); wi_free(&im); ta_free(&field); if(raster) free((char *)raster);discard_undo();if(preview)free((char *)preview);
    return 0;
}
