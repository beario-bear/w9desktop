#include "w9wait.h"
/* W9 Clock -- native HP Windows/9000 analogue clock, HP-UX 7. */
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/time.h>
#include <time.h>
#include <starbase.c.h>
#include <window.h>
#include <signal.h>
#include "clockface.h"
#include "w9reg.h"
extern char *malloc(),*getenv();
extern void free();
static int W=220,H=220,RW,RH,colors;
static int gd= -1,wd= -1,wmfd= -1,alive=1,debug,refresh=1;
static unsigned char *face,*work,*blit;
static int bw,bh,prev_l,prev_t,prev_r,prev_b;
static ClockColors pal;
static int rgb[256][3];
static void stop() { alive=0; }
static int near(v)
unsigned long v;
{
    int r,g,b,i,dr,dg,db,best=0;
    long d,bd=0x7fffffffL;
    r=(v>>16)&255; g=(v>>8)&255; b=v&255;
    for(i=0;i<colors;i++) {
        dr=r-rgb[i][0]; dg=g-rgb[i][1]; db=b-rgb[i][2];
        d=(long)dr*dr+(long)dg*dg+(long)db*db;
        if(d<bd) { best=i; bd=d; if(!d) break; }
    }
    return best;
}
static void palette()
{
    float cmap[256][3]; int i,j,n;
    inquire_color_table(gd,0,colors,cmap);
    for(i=0;i<colors;i++) for(j=0;j<3;j++) {
        n=(int)(cmap[i][j]*255.0+0.5);
        rgb[i][j]=n<0?0:n>255?255:n;
    }
    pal.bg=near(0xddddddL); pal.face=near(0xf4eed9L);
    pal.ink=near(0L); pal.hour=near(0x24365aL);
    pal.minute=near(0x435b88L); pal.second=near(0xb02020L);
    if(pal.face==pal.ink) { pal.ink=0; pal.face=1; }
    if(pal.bg==pal.ink) pal.bg=pal.face;
    if(pal.hour==pal.face) pal.hour=pal.ink;
    if(pal.minute==pal.face) pal.minute=pal.ink;
    if(pal.second==pal.face) pal.second=pal.ink;
}
static void release()
{
    if(face) free((char *)face);
    if(work) free((char *)work);
    if(blit) free((char *)blit);
    face=work=blit=0; bw=bh=0;
}
static int buffers()
{
    Canvas c;
    long n=(long)W*H;
    if(bw==W&&bh==H&&face&&work&&blit) return 0;
    release();
    face=(unsigned char *)malloc(n);
    work=(unsigned char *)malloc(n);
    blit=(unsigned char *)malloc(n);
    if(!face||!work||!blit) { release(); return -1; }
    bw=W; bh=H; cf_init(&c,face,W,H); cf_face(&c,&pal);
    prev_l=0; prev_t=0; prev_r=W-1; prev_b=H-1;
    refresh=1; return 0;
}
static void draw(tm)
struct tm *tm;
{
    Canvas c;
    int l,t,r,b,i,w,h;
    unsigned char *d;
    if(buffers()<0) { fprintf(stderr,"W9 Clock: out of memory\n"); alive=0; return; }
    /* Compose a fresh frame in memory, ship only the union of the old
     * and new hands (entire window after repaint/resize). */
    memcpy((char *)work,(char *)face,(long)W*H);
    cf_init(&c,work,W,H);
    cf_hands(&c,&pal,tm->tm_hour,tm->tm_min,tm->tm_sec);
    if(refresh) dcblock_write(gd,0,0,W,H,work,FALSE);
    else {
        l=c.left<prev_l?c.left:prev_l; t=c.top<prev_t?c.top:prev_t;
        r=c.right>prev_r?c.right:prev_r; b=c.bottom>prev_b?c.bottom:prev_b;
        if(l<0) l=0; if(t<0) t=0; if(r>=W) r=W-1; if(b>=H) b=H-1;
        w=r-l+1; h=b-t+1;
        if(w>0&&h>0) {
            d=blit;
            for(i=t;i<=b;i++) {
                memcpy((char *)d,(char *)work+(long)i*W+l,w);
                d+=w;
            }
            dcblock_write(gd,l,t,w,h,blit,FALSE);
        }
    }
    prev_l=c.left; prev_t=c.top; prev_r=c.right; prev_b=c.bottom;
    make_picture_current(gd); refresh=0;
    if(debug) {
        printf("tick %02d:%02d:%02d %dx%d\n",tm->tm_hour,tm->tm_min,tm->tm_sec,W,H);
        fflush(stdout);
    }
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
    if(W<32||H<32) return -1;
    wx=sw-W-36; wy=60;
    if(wy+H+30>sh) wy=30;
    if(wcreate_graphics(wmfd,path,wx,wy,W,H,RW,RH,FALSE,TRUE)) return -1;
    wminquire(wmfd,"WMDRIVER",driver);
    if((gd=gopen(path,OUTDEV,driver,0))<0||winit(gd)) return -1;
    wautodestroy(gd,1); wrecover(gd,1);
    mapping_mode(gd,TRUE); clip_indicator(gd,CLIP_TO_RECT);
    if(colors<2) colors=2; if(colors>256) colors=256;
    palette();
    wsetlabel(gd,"W9 Clock");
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
    if(gd>=0) { wterminate(gd); gclose(gd); }
    if(wmfd>=0) close(wmfd);
    release();
}
static void packet(p)
struct event_code *p;
{
    int c=p->control_byte,k=p->data_byte,x,y,w,h,px,py,rw,rh;
    if(debug) { printf("event %x %d %d %d %d\n",c,k,p->event_byte,p->x,p->y); fflush(stdout); }
    if(c&K_EVENT) {
        switch(p->event_byte) {
        case K_DESTROY: alive=0; return;
        case K_REPAINT: case K_ICON_EXP: refresh=1; return;
        case K_SIZE_LR_CT:
            if(!wgetcoords(gd,&x,&y,&w,&h,&px,&py,&rw,&rh)&&w>0&&h>0&&w<=RW&&h<=RH) {
                W=w; H=h; refresh=1;
            }
            return;
        case K_BUTTON: break;
        default: return;
        }
    }
    if(k==K_BUTTON1&&(c&(K_EVENT|K_SPECIAL))) {
        if(!(c&K_UP)) { wtop(gd,TRUE); wselect(gd,TRUE); refresh=1; }
    } else if(!(c&(K_EVENT|K_UP|K_SPECIAL))) {
        if((c&K_CONTROL_B)&&k>=64&&k<128) k&=31;
        if(k==17||k=='q'||k=='Q') alive=0;
    }
}
int main(argc,argv)
int argc;
char **argv;
{
    struct event_code packets[25];
    struct timeval tv;
    struct tm *tm;
    time_t now,last;
    int n,i;
    if(argc!=1) { fprintf(stderr,"usage: waclock\n"); return 1; }
    debug=getenv("WACLOCK_DEBUG")!=0;
    signal(SIGINT,stop); signal(SIGTERM,stop); signal(SIGHUP,stop);
    if(openwin()<0) { perror("W9 Clock window setup"); closewin(); return 1; }
    last=(time_t)-1;
    while(alive) {
        n=winput_read(wd,packets,25);
        for(i=0;i<n&&alive;i++) packet(&packets[i]);
        now=time((time_t *)0);
        if(alive&&(refresh||now!=last)) {
            tm=localtime(&now);
            if(tm) draw(tm);
            last=now;
        }
        if(alive)w9wait(wd,w9until(last+1),n);
    }
    closewin(); return 0;
}
