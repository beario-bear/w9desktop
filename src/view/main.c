#include "w9wait.h"
/* W9 View - HP Windows/9000 image viewer. Native window and
 * filename field reuse WEdit; RGB palette rendering derived from Archaic. */
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/time.h>
#include <starbase.c.h>
#include <window.h>
#include <signal.h>
#include "wtextarea.h"
#include "image.h"
#include "w9reg.h"
extern char *malloc(),*getenv();
extern void free();
#define CW WTA_CW
#define CH WTA_CH
static int W=740,H=520,RW,RH,colors,black,white,chrome;
static int gd= -1,wd= -1,wmfd= -1,font= -1,alive=1,debug,redraw_needed=1;
static int mode,menu,fit=1,panx,pany,dx,dy,dw,dh,fx,fy,fw;
static int rx,ry,rw,rh,cachew,cacheh,cachex,cachey,cachefit= -1;
static unsigned char *raster;
static unsigned char mapped[32768],valid[32768];
static int rgb[256][3];
static TextArea field;
static WImage im;
static char filename[256],notice[100];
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
    dw=min(W-24,560); dh=140; dx=(W-dw)/2; dy=(H-dh)/2;
    fx=dx+12; fy=dy+50; fw=dw-24; ta_view(&field,1,(fw-6)/CW);
}
static void image_draw()
{
    int vw=W-16,vh=H-66,i,j,sx,sy,k,col,v,e,n;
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
    rx=(W-rw)/2; ry=34+(vh-rh)/2;
    if(cachefit!=fit||cachex!=panx||cachey!=pany||cachew!=rw||cacheh!=rh) {
        if(raster) free((char *)raster);
        raster=(unsigned char *)malloc((long)rw*rh);
        if(!raster) { setnotice("Not enough display memory"); return; }
        /* Floyd-Steinberg error diffusion in the displayed raster only.
         * Two padded scanlines of error; preserve the source RGB buffer.
         * Fall back to nearest colour if temporary memory is unavailable. */
        d=raster; n=(rw+2)*3;
        err=(int *)malloc((long)n*2*sizeof(int));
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
static int open_image(name)
char *name;
{
    char title[96],*base;
    if(strlen(name)>=sizeof(filename)){strcpy(notice,"Path name too long");return -1;}
    if(wi_open(name,&im,notice)) return -1;
    strcpy(filename,name); mode=menu=0; panx=pany=0; fit=1; invalidate();
    base=strrchr(name,'/'); base=base?base+1:name;
    sprintf(title,"W9 View - %.75s",base);
    wsetlabel(gd,title);
    if(debug) { printf("opened %s %dx%d %s\n",im.format,im.w,im.h,name); fflush(stdout); }
    redraw_needed=1; return 0;
}
static void dialog()
{
    box(dx,dy,dw,dh,chrome);
    rect(dx+1,dy+1,dw-2,24,black);
    str(dx+8,dy+5,"Open image",white,black);
    str(dx+12,dy+30,"Filename:",black,chrome);
    box(fx,fy,fw,22,white);
    wta_draw(&field,gd,fx+3,fy+3,W,H,black,white,1);
    button(dx+12,dy+85,96,"Open"); button(dx+120,dy+85,96,"Cancel");
    if(notice[0]) label(dx+12,dy+dh-20,notice,min(strlen(notice),(dw-24)/CW),black,chrome);
}
static void redraw()
{
    char s[128];
    if(W<300||H<180) {
        rect(0,0,W,H,white); str(8,8,"Enlarge W9 View window",black,white);
    } else {
        geometry(); rect(0,0,W,H,white);
        rect(0,0,W,26,chrome); rect(0,25,W,1,black);
        str(10,5,"File",black,chrome);
        str(80,5,fit?"Actual size (1)":"Fit (F)",black,chrome);
        if(im.rgb) image_draw();
        else str(12,40,"File > Open...  (Ctrl-O)",black,white);
        rect(0,H-23,W,23,chrome); rect(0,H-23,W,1,black);
        if(im.rgb) {
            sprintf(s,"%s %dx%d  %s",im.format,im.w,im.h,fit?"Fit":"1:1");
            if(!fit) sprintf(s+strlen(s),"  %d,%d",panx,pany);
            str(8,H-19,s,black,chrome);
        }
        if(notice[0]&&!mode) str(8,H-19,notice,black,chrome);
        if(menu) {
            box(4,25,184,50,chrome);
            str(10,29,"Open...      Ctrl-O",black,chrome);
            str(10,53,"Quit         Ctrl-Q",black,chrome);
        }
        if(mode) dialog();
    }
    make_picture_current(gd); redraw_needed=0;
}
static void start_open()
{
    ta_clear(&field); ta_insert(&field,filename,strlen(filename)); ta_all(&field);
    mode=1; menu=0; setnotice("");
}
static void accept()
{
    char name[256]; int n=ta_read(&field,0,name,255);
    name[n]=0;
    if(!n) setnotice("Enter a filename");
    else open_image(name);
}
static void key(c,k)
int c,k;
{
    int m=0,b=0,extend=0;
    char ch;
    if(!wta_decode(c,k,&m,&b,&extend)) return;
    if(!m&&b==27) { mode=menu=0; setnotice(""); return; }
    if(mode) {
        if(!m&&b==13) { accept(); return; }
        setnotice("");
        if(!m) {
            if(b==8) m=WTA_BACKSPACE; else if(b==127) m=WTA_DELETE;
            else if(b==1) { ta_all(&field); return; }
            else if(b==2) m=WTA_HOME; else if(b==5) m=WTA_END;
        }
        if(m==WTA_BACKSPACE||m==WTA_DELETE) ta_delete(&field,m);
        else if(m==WTA_LEFT||m==WTA_RIGHT||m==WTA_HOME||m==WTA_END) ta_move(&field,m,extend);
        else if(!m&&b>=32&&b<=126) { ch=b; ta_insert(&field,&ch,1); }
        ta_reveal(&field); return;
    }
    menu=0;
    if(!m&&b==15) start_open();
    else if(!m&&b==17) alive=0;
    else if(!m&&(b=='f'||b=='F')) fit=1;
    else if(!m&&b=='1') fit=0;
    else if(!fit) {
        if(m==WTA_LEFT) panx-=32; else if(m==WTA_RIGHT) panx+=32;
        else if(m==WTA_UP) pany-=32; else if(m==WTA_DOWN) pany+=32;
        else if(m==WTA_PGUP) pany-=H-66; else if(m==WTA_PGDN) pany+=H-66;
        else if(m==WTA_HOME) panx=pany=0;
    }
}
static void click(x,y)
int x,y;
{
    if(W<300||H<180) return;
    if(mode) {
        if(inside(x,y,fx,fy,fw,22)) ta_place(&field,0,max(0,(x-fx-3+CW/2)/CW),0);
        else if(inside(x,y,dx+12,dy+85,96,24)) accept();
        else if(inside(x,y,dx+120,dy+85,96,24)) { mode=0; setnotice(""); }
        return;
    }
    if(y<26) {
        if(x<60) menu=!menu;
        else if(x>=70&&x<230) { fit=!fit; menu=0; }
        return;
    }
    if(menu) {
        menu=0;
        if(inside(x,y,4,26,184,24)) start_open();
        else if(inside(x,y,4,50,184,24)) alive=0;
    }
}
static void packet(p)
struct event_code *p;
{
    int c=p->control_byte,k=p->data_byte,x,y,w,h,px,py,rw0,rh0;
    if(debug) { printf("event %x %d %d %d %d\n",c,k,p->event_byte,p->x,p->y); fflush(stdout); }
    redraw_needed=1;
    if(c&K_EVENT) {
        switch(p->event_byte) {
        case K_DESTROY: alive=0; return;
        case K_REPAINT: case K_ICON_EXP: return;
        case K_SIZE_LR_CT:
            if(!wgetcoords(gd,&x,&y,&w,&h,&px,&py,&rw0,&rh0)&&w>0&&h>0&&w<=RW&&h<=RH) {
                W=w; H=h; geometry(); ta_reveal(&field);
            }
            return;
        case K_BUTTON: break;
        default: return;
        }
    }
    if(k==K_BUTTON1&&(c&(K_EVENT|K_SPECIAL))) {
        if(!(c&K_UP)) { wtop(gd,TRUE); wselect(gd,TRUE); click(p->x,p->y); }
    } else if(!(c&K_EVENT)) key(c,k);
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
    if(argc>2||(argc>1&&strlen(argv[1])>255)) { fprintf(stderr,"usage: wview [filename]\n"); return 1; }
    if(ta_init(&field,255)) return 1;
    debug=getenv("WVIEW_DEBUG")!=0;
    signal(SIGINT,stop); signal(SIGTERM,stop); signal(SIGHUP,stop);
    if(openwin()<0) { perror("W9 View window setup"); closewin(); return 1; }
    wsetlabel(gd,"W9 View");
    if(argc>1) open_image(argv[1]);
    redraw();
    while(alive) {
        n=winput_read(wd,packets,25);
        for(i=0;i<n&&alive;i++) packet(&packets[i]);
        if(alive&&redraw_needed) redraw();
        if(alive)w9wait(wd,W9_IDLE,n);
    }
    closewin(); wi_free(&im); ta_free(&field); if(raster) free((char *)raster);
    return 0;
}
