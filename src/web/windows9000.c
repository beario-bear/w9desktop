#include "w9wait.h"
/* Native HP Windows/9000 display, HP-UX 7, K&R C.
 * Uses Archaic's portable framebuffer; no X11 dependency. */
#include "w9fb.h"
#include <fcntl.h>
#include <sys/types.h>
#include <sys/time.h>
#include <starbase.c.h>
#include <window.h>
#include <signal.h>
#include "w9reg.h"

extern char *malloc(), *getenv();
extern void free();
static int wmfd = -1, gd = -1, wd = -1, dead, depth, colors;
static char path[128];
static unsigned char raster[65536];
static float cmap[256][3];
static int rgb[256][3], ncolor, unique;
static unsigned int tag[4096];
static unsigned char mapped[4096], valid[4096];
static struct event_code packets[25];
static int np, ip, buttons, debug;
static long geometry_checked;
int g_bar=0;

void g_sbar(pos,max,vis)
long pos,max,vis;
{
    int size;
    if(gd<0 || dead) return;
    if(max<=0) { wscroll_set(gd,SCROLLBAR_V,SCROLLBAR_USERMODE); return; }
    size=(int)((double)vis*max/(max+vis));
    if(size<1) size=1;
    wscroll_set(gd,SCROLLBAR_V,SCROLLBAR_USERMODE|SCROLLBAR_ARROWS|SCROLLBAR_ELEVATOR|SCROLLBAR_SCALE,
         (int)pos,0,(int)max,size);
}
long g_colors()
{
    return unique>2 ? (long)ncolor : 2L;
}
int g_fd()
{
    return -1;
}
long g_ms()
{
    struct timeval tv;
    gettimeofday(&tv, (struct timezone *)0);
    return (tv.tv_sec % 1000000L)*1000L + tv.tv_usec/1000L;
}
void g_title(s)
char *s;
{
    if(gd>=0 && !dead) wsetlabel(gd,s);
}
/* Use the window system's existing color table; never redefine it. */
static void palette()
{
    int i,j,k,count;
    ncolor=colors;
    if(ncolor<2) ncolor=2;
    if(ncolor>256) ncolor=256;
    inquire_color_table(gd,0,ncolor,cmap);
    unique=0;
    for(i=0;i<ncolor;i++) {
        for(k=0;k<3;k++) {
            count=(int)(cmap[i][k]*255.0+0.5);
            if(count<0) count=0;
            if(count>255) count=255;
            rgb[i][k]=count;
        }
        for(j=0;j<i;j++)
            if(rgb[i][0]==rgb[j][0] && rgb[i][1]==rgb[j][1] && rgb[i][2]==rgb[j][2]) break;
        if(j==i) unique++;
        if(debug && i<16) fprintf(stderr,"palette %d %d %d %d\n",i,rgb[i][0],rgb[i][1],rgb[i][2]);
    }
    if(unique<2) {
        ncolor=unique=2;
        rgb[0][0]=rgb[0][1]=rgb[0][2]=0;
        rgb[1][0]=rgb[1][1]=rgb[1][2]=255;
    }
    if(debug) fprintf(stderr,"palette %d entries, %d unique\n",ncolor,unique);
}
static int pixel(v)
unsigned int v;
{
    int h,i,r,g,b,dr,dg,db,best=0;
    long dist,bd;
    h=((v>>12)^v^(v>>6))&4095;
    if(valid[h] && tag[h]==v) return mapped[h];
    { unsigned int c=FB_RGB(v); r=(c>>16)&255; g=(c>>8)&255; b=c&255; }
    bd=0x7fffffffL;
    for(i=0;i<ncolor;i++) {
        dr=r-rgb[i][0]; dg=g-rgb[i][1]; db=b-rgb[i][2];
        dist=(long)dr*dr*2+(long)dg*dg*4+(long)db*db;
        if(dist<bd) { best=i; bd=dist; if(!dist) break; }
    }
    tag[h]=v; mapped[h]=best; valid[h]=1;
    return best;
}
void g_flush()
{
    int x,y,w,h,i,j,k,rows,band;
    FBPIX *p;
    unsigned char *d;
    if(gd<0 || dead || fbx0>=fbx1) return;
    x=fbx0; y=fby0; w=fbx1-x; h=fby1-y;
    band=sizeof raster/w;
    if(band<1) return;
    for(k=0;k<h;k+=rows) {
        rows=h-k; if(rows>band) rows=band;
        d=raster;
        for(j=0;j<rows;j++) {
            p=fb+(long)(y+k+j)*fbw+x;
            for(i=0;i<w;i++) *d++=pixel(p[i]);
        }
        dcblock_write(gd,x,y+k,w,rows,raster,FALSE);
    }
    make_picture_current(gd);
    fb_done();
}
void g_close()
{
    if(wd>=0) close(wd);
    if(gd>=0) {
        wterminate(gd);
        gclose(gd);
    }
    if(wmfd>=0) close(wmfd);
    wd=gd=wmfd = -1;
}
int g_open(geom,w,h)
char *geom;
int *w,*h;
{
    char wmname[128], name[40], driver[40];
    int wx,wy,ix,iy,sw,sh,sfkh,gw=800,gh=600,flags;
    if(!getenv("WMDIR")) {
        fprintf(stderr,"Set WMDIR to the active Windows/9000 directory\n");
        return -1;
    }
    debug=getenv("ARCHAIC_WDEBUG")!=0;
    wmpathmake("WMDIR","wm",wmname);
    if((wmfd=open(wmname,O_RDWR))<0 || winit(wmfd)) goto fail;
    wdfltpos(wmfd,5,&wx,&wy,&ix,&iy,name);
    wmpathmake("WMDIR",name,path);
    wgetscreen(wmfd,&sw,&sh,&depth,&colors,&sfkh);
    wx=32; wy=48;
    fb_geom(geom,&gw,&gh,&wx,&wy);
    if(gw<200) gw=200;
    if(gh<120) gh=120;
    if(gw>sw-32) gw=sw-32;
    if(gh>sh-64) gh=sh-64;
    if(wx<0 || wx+gw+8>sw) wx=16;
    if(wy<0 || wy+gh+28>sh) wy=32;
    if(wcreate_graphics(wmfd,path,wx,wy,gw,gh,sw-32,sh-64,FALSE,TRUE)) goto fail;
    wminquire(wmfd,"WMDRIVER",driver);
    if((gd=gopen(path,OUTDEV,driver,0))<0 || winit(gd)) goto fail;
    wautodestroy(gd,1); wrecover(gd,1);
    /* Anisotropic mapping spans the full raster, not a centered square. */
    mapping_mode(gd,TRUE);
    clip_indicator(gd,CLIP_TO_RECT);
    palette();
    wsetlabel(gd,"W9 Web - Archaic");
    wsetecho(gd,3,0,0,FALSE);
    if((wd=open(path,O_RDWR|O_NDELAY))<0 || winit(wd)) goto fail;
    if(wgskbd(wd,2)<0) goto fail;
    flags=fcntl(wd,F_GETFL,0);
    if(flags<0 || fcntl(wd,F_SETFL,flags|O_NDELAY)<0) goto fail;
    /* Best effort reserve the largest view just once. */
    fb_reserve((long)(sw-32)*(sh-64));
    if(fb_size(gw,gh)<0) goto fail;
    wscroll_set(gd,SCROLLBAR_H|SCROLLBAR_V,SCROLLBAR_USERMODE);
    wtop(gd,TRUE); wselect(gd,TRUE);
    *w=gw; *h=gh;
    geometry_checked=g_ms();
    if(debug) fprintf(stderr,"window %s %dx%d depth %d colors %d\n",path,gw,gh,depth,colors);
    return 0;
fail:
    perror("Windows/9000");
    g_close();
    return -1;
}
static int scroll(e,y,key)
Event *e;
int y,key;
{
    e->type=E_SCROLL; e->y=y; e->key=key;
    return 1;
}
/* Reconcile the framebuffer against the current view on the input
 * descriptor. A repaint or lost event can be the only indication that
 * the non-retained window was resized. */
static int geometry(e)
Event *e;
{
    int x,y,w,h,dx,dy,rw,rh;
    geometry_checked=g_ms();
    if(wgetcoords(wd,&x,&y,&w,&h,&dx,&dy,&rw,&rh)) {
        if(debug) perror("wgetcoords");
        return 0;
    }
    if(w<=0 || h<=0 || w>rw || h>rh) return 0;
    if(w==fbw && h==fbh) return 0;
    if(debug) fprintf(stderr,"resize view %dx%d -> %dx%d (raster %dx%d)\n",fbw,fbh,w,h,rw,rh);
    if(fb_size(w,h)<0) {
        fprintf(stderr,"archaic: unable to allocate %dx%d framebuffer; restoring %dx%d\n",w,h,fbw,fbh);
        wsize(wd,fbw,fbh);
        return 0;
    }
    e->type=E_SIZE; e->x=e->y=0; e->w=w; e->h=h;
    return 1;
}
static int packet(e,p)
Event *e;
struct event_code *p;
{
    int c=p->control_byte,k=p->data_byte, b;
    if(debug) fprintf(stderr,"event %x %d %d %d %d\n",c,k,p->event_byte,p->x,p->y);
    e->x=p->x; e->y=p->y;
    if(c&K_EVENT) {
        switch(p->event_byte) {
        case K_DESTROY: dead=1; e->type=E_QUIT; return 1;
        case K_REPAINT:
        case K_ICON_EXP:
            if(geometry(e)) return 1;
            e->type=E_EXPOSE; e->x=e->y=0; e->w=fbw; e->h=fbh; return 1;
        case K_SIZE_LR_CT:
        case K_SELECTED:
        case K_MOVE_CT:
            return geometry(e);
        case K_SB_ARROW:
            if(p->y) return scroll(e,p->y,S_STEP);
            return 0;
        case K_ELEV_CT:
            if(p->x==SCROLLBAR_V) return scroll(e,p->y,S_TO);
            return 0;
        case K_USELECTED:
            buttons=0; winput_conf(wd,K_TRACK,0); return 0;
        case K_OVERFLOW:
            buttons=0; winput_conf(wd,K_TRACK,0);
            if(geometry(e)) return 1;
            e->type=E_EXPOSE; e->x=e->y=0; e->w=fbw; e->h=fbh; return 1;
        case K_MOUSE_MOVE:
            if(buttons) { e->type=E_MOVE; return 1; }
            return 0;
        case K_BUTTON:
            /* Button information is also encoded in data_byte. */
            break;
        default: return 0;
        }
    }
    if(k>=K_BUTTON1 && k<=K_BUTTON3 && (c&(K_EVENT|K_SPECIAL))) {
        b=k-K_BUTTON1+1;
        if(c&K_UP) buttons&=~(1<<(b-1));
        else {
            buttons|=1<<(b-1);
            wtop(gd,TRUE); wselect(gd,TRUE);
        }
        winput_conf(wd,K_TRACK,buttons?1:0);
        e->key=b; e->type=(c&K_UP)?E_UP:E_DOWN; return 1;
    }
    if((c&K_UP)||(c&K_EVENT)) return 0;
    if(c&K_SPECIAL) {
        switch(k) {
        case K_TAB:k=9;break;
        case K_RETURN:case K_ENTER:case K_NP_ENTER:k=13;break;
        case K_BACKSPACE:k=8;break;
        case K_DELETE_CHAR:k=127;break;
        case K_UP_ARROW:return scroll(e,-1,S_STEP);
        case K_DOWN_ARROW:return scroll(e,1,S_STEP);
        case K_PREV:return scroll(e,-1,S_PAGE);
        case K_NEXT:return scroll(e,1,S_PAGE);
        case K_STOP:k=27;break;
        default:return 0;
        }
    }
    if((c&K_CONTROL_B) && k>=64 && k<128) k&=31;
    e->type=E_KEY; e->key=k; return 1;
}
int g_event(e,wait)
Event *e;
int wait;
{
    struct timeval tv;
    long now,start=g_ms();
    if(wd<0 || dead) return 0;
    for(;;) {
        if(ip>=np) {
            np=winput_read(wd,packets,25); ip=0;
            if(np<0) np=0;
        }
        while(ip<np) if(packet(e,&packets[ip++])) return 1;
        now=g_ms();
        if(now<geometry_checked || now-geometry_checked>=W9_IDLE)
            if(geometry(e)) return 1;
        if(!wait || (wait==2 && g_ms()-start>=100)) return 0;
        w9wait(wd,wait==2?100L-(g_ms()-start):W9_IDLE,0);
    }
}
