#include "w9wait.h"
/* W9 Power Tiles: original keyboard-operated number merging game.
 * Native HP Windows/9000, HP-UX 7, K&R C.
 * Engine can be compiled separately using -DENGINE_ONLY for tests. */
#include <stdio.h>
#include <string.h>
#define N 4
#define GOAL 4096
#define LEFT 0
#define RIGHT 1
#define UP 2
#define DOWN 3
struct game { int b[N][N]; long score; unsigned long rng; };
static struct game game;

/* Traverse each line from the destination edge; merge disjoint pairs. */
static int slide(s,dir)
struct game *s;
int dir;
{
    int l,i,r,c,k,n,m,changed=0;
    int in[N],out[N],rr[N],cc[N];
    for(l=0;l<N;l++) {
        n=m=0;
        for(i=0;i<N;i++) {
            r=dir==LEFT||dir==RIGHT ? l : dir==UP ? i : N-1-i;
            c=dir==UP||dir==DOWN ? l : dir==LEFT ? i : N-1-i;
            rr[i]=r; cc[i]=c;
            if(s->b[r][c]) in[n++]=s->b[r][c];
        }
        for(i=0;i<n;i++) {
            k=in[i];
            if(i+1<n && in[i+1]==k) { k*=2; ++i; s->score+=k; }
            out[m++]=k;
        }
        while(m<N) out[m++]=0;
        for(i=0;i<N;i++) {
            if(s->b[rr[i]][cc[i]]!=out[i]) changed=1;
            s->b[rr[i]][cc[i]]=out[i];
        }
    }
    return changed;
}
static unsigned long next(s)
struct game *s;
{
    s->rng=(s->rng*1664525L+1013904223L)&0xffffffffL;
    return s->rng>>8;
}
static int spawn(s)
struct game *s;
{
    int r,c,n=0,k,freecell[N*N];
    for(r=0;r<N;r++) for(c=0;c<N;c++)
        if(!s->b[r][c]) freecell[n++]=r*N+c;
    if(!n) return 0;
    k=freecell[next(s)%n];
    s->b[k/N][k%N]=next(s)%10==0?4:2;
    return 1;
}
/* 0 playing, 1 target reached, 2 no available move. */
static int state(s)
struct game *s;
{
    int r,c,empty=0,pair=0;
    for(r=0;r<N;r++) for(c=0;c<N;c++) {
        if(s->b[r][c]>=GOAL) return 1;
        if(!s->b[r][c]) empty=1;
        if(r+1<N && s->b[r][c]==s->b[r+1][c]) pair=1;
        if(c+1<N && s->b[r][c]==s->b[r][c+1]) pair=1;
    }
    return empty||pair ? 0 : 2;
}
static void restart(s,seed)
struct game *s;
unsigned long seed;
{
    memset((char *)s,0,sizeof(*s)); s->rng=seed;
    spawn(s); spawn(s);
}
static int move(s,d)
struct game *s;
int d;
{
    if(state(s)||!slide(s,d)) return 0;
    spawn(s); return 1;
}
static int tests()
{
    struct game s,t;
    int r,c,d,error=0,count=0;
    memset((char *)&s,0,sizeof(s));
    s.b[0][0]=s.b[0][1]=s.b[0][2]=s.b[0][3]=2;
    if(!slide(&s,LEFT)||s.b[0][0]!=4||s.b[0][1]!=4||s.b[0][2]||s.score!=8) error++;
    memset((char *)&s,0,sizeof(s));
    s.b[0][0]=s.b[0][1]=2; s.b[0][2]=4;
    if(!slide(&s,LEFT)||s.b[0][0]!=4||s.b[0][1]!=4||s.score!=4) error++;
    for(d=0;d<4;d++) {
        memset((char *)&s,0,sizeof(s));
        r=d==UP?3:0; c=d==LEFT?3:0;
        s.b[r][c]=2;
        if(d==LEFT||d==UP) { if(!slide(&s,d)||s.b[0][0]!=2) error++; }
        else if(!slide(&s,d)||s.b[d==DOWN?3:0][d==RIGHT?3:0]!=2) error++;
        t=s; if(move(&s,d)||memcmp((char *)&s,(char *)&t,sizeof(s))) error++;
    }
    restart(&s,42L); restart(&t,42L);
    if(memcmp((char *)&s,(char *)&t,sizeof(s))) error++;
    for(r=0;r<N;r++) for(c=0;c<N;c++) if(s.b[r][c]) count++;
    if(count!=2||state(&s)) error++;
    for(r=0;r<N;r++) for(c=0;c<N;c++) s.b[r][c]=2<<((r+c)%2);
    if(state(&s)!=2||spawn(&s)) error++;
    s.b[0][0]=GOAL; if(state(&s)!=1) error++;
    memset((char *)&s,0,sizeof(s)); s.rng=42; s.b[3][3]=2;
    if(!move(&s,UP)||s.b[0][3]!=2) error++;
    count=0; for(r=0;r<N;r++) for(c=0;c<N;c++) if(s.b[r][c]) count++;
    if(count!=2||s.score) error++;
    printf("W9 Power Tiles engine: %s (%d errors)\n",error?"FAIL":"PASS",error);
    return error!=0;
}
#ifdef ENGINE_ONLY
int main() { return tests(); }
#else
#include <fcntl.h>
#include <sys/types.h>
#include <sys/time.h>
#include <starbase.c.h>
#include <window.h>
#include <signal.h>
#include "w9reg.h"
extern char *malloc(), *getenv();
extern void free();
extern long time();
static int wmfd = -1,gd = -1,wd = -1,alive=1,dead=0,debug=0,W=424,H=480,RW,RH,colors;
static char path[128];
static unsigned char *raster;
static float cmap[256][3];
static int pal[256][3];
/* Original navy, cyan, blue, jade and berry palette. */
static unsigned long tints[]={0x26394b,0x84cadd,0x509dc5,0x356dba,0x387c79,0x27895d,0x9260ac,0xb15a83,0xb95156,0xce792c,0xe4b443,0xf4dc78,0xf7efcb};
static int tilecol[13],ink[13],background,white;
static int nearest(rgb)
unsigned long rgb;
{
    int i,r,g,b,dr,dg,db,best=0;
    long dist,min=0x7fffffffL;
    r=(rgb>>16)&255; g=(rgb>>8)&255; b=rgb&255;
    for(i=0;i<colors;i++) {
        dr = r-pal[i][0]; dg = g-pal[i][1]; db = b-pal[i][2];
        dist=(long)dr*dr*2+(long)dg*dg*4+(long)db*db;
        if(dist<min) { min=dist; best=i; }
    }
    return best;
}
static void palette()
{
    int i,k;
    if(colors<2) colors=2; if(colors>256) colors=256;
    inquire_color_table(gd,0,colors,cmap);
    for(i=0;i<colors;i++) for(k=0;k<3;k++) pal[i][k]=(int)(255.0*cmap[i][k]+0.5);
    background=nearest(0x101923L); white=nearest(0xffffffL);
    for(i=0;i<13;i++) {
        tilecol[i]=nearest(tints[i]);
        k=pal[tilecol[i]][0]*2+pal[tilecol[i]][1]*5+pal[tilecol[i]][2];
        ink[i]=k>1070?nearest(0x101923L):white;
    }
}
static void rect(x,y,w,h,col)
int x,y,w,h,col;
{
    int j;
    if(x<0) { w+=x; x=0; } if(y<0) { h+=y; y=0; }
    if(x+w>W) w=W-x; if(y+h>H) h=H-y;
    if(w<=0||h<=0) return;
    for(j=0;j<h;j++) memset((char *)(raster+(long)(y+j)*W+x),col,w);
}
/* Original 5x7 pixel glyphs; no system or third-party font needed. */
static char chars[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ -:/";
static unsigned char glyph[][7]={
 {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14},
 {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{15,16,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},{7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},{17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},{17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
 {0,0,0,0,0,0,0},{0,0,0,31,0,0,0},{0,4,4,0,4,4,0},{1,2,2,4,8,8,16}
};
static int tw(s,n)
char *s; int n;
{ return ((int)strlen(s)*6-1)*n; }
static void text(x,y,s,n,col)
int x,y,n,col; char *s;
{
    int i,j,k; char *p;
    for(;*s;s++,x+=6*n) {
        p=strchr(chars,*s); if(!p) continue;
        k=p-chars;
        for(i=0;i<7;i++) for(j=0;j<5;j++)
            if(glyph[k][i]&(16>>j)) rect(x+j*n,y+i*n,n,n,col);
    }
}
static void centered(x,y,w,s,n,col)
int x,y,w,n,col; char *s;
{ text(x+(w-tw(s,n))/2,y,s,n,col); }
static void redraw()
{
    int r,c,cell,gap=6,x,y,n,lev,k,scale,board,s,small;
    char b[48];
    if(!raster||dead) return;
    rect(0,0,W,H,background);
    cell=(W-25)/4;
    if(cell>(H-91)/4) cell=(H-91)/4;
    if(cell<14) { dcblock_write(gd,0,0,W,H,raster,FALSE); make_picture_current(gd); return; }
    board=4*cell+3*gap; cell=(cell*4-3*gap)/4; board=4*cell+3*gap;
    x=(W-board)/2; y=49;
    small=W>=330?2:1;
    text(x,8,"POWER TILES",small,white);
    sprintf(b,"SCORE %ld",game.score);
    text(x,28,b,small,white);
    text(x+board-tw("GOAL 4096",small),28,"GOAL 4096",small,white);
    for(r=0;r<N;r++) for(c=0;c<N;c++) {
        n=game.b[r][c]; lev=0; k=n;
        while(k>1 && lev<12) { lev++; k/=2; }
        rect(x+c*(cell+gap),y+r*(cell+gap),cell,cell,tilecol[lev]);
        if(n) {
            sprintf(b,"%d",n); scale=(cell-10)/(6*(int)strlen(b)-1);
            if(scale>5) scale=5; if(scale<1) scale=1;
            centered(x+c*(cell+gap),y+r*(cell+gap)+(cell-7*scale)/2,cell,b,scale,ink[lev]);
        }
    }
    s=state(&game);
    centered(0,y+board+8,W,s==1?"TARGET REACHED":s==2?"NO MOVES LEFT":"ARROW KEYS - MERGE",small,white);
    centered(0,y+board+25,W,"N NEW GAME   Q QUIT",small,white);
    dcblock_write(gd,0,0,W,H,raster,FALSE); make_picture_current(gd);
}
static void stop() { alive=0; }
static void closewin()
{
    if(wd>=0) close(wd);
    if(gd>=0) { if(!dead) wterminate(gd); gclose(gd); }
    if(wmfd>=0) close(wmfd);
    if(raster) free((char *)raster);
}
static int openwin()
{
    char wmname[128],name[40],driver[40];
    int x,y,ix,iy,sw,sh,dep,sfkh,flags;
    if(!getenv("WMDIR")) { fprintf(stderr,"Set WMDIR to the active Windows/9000 directory\n"); return -1; }
    wmpathmake("WMDIR","wm",wmname);
    if((wmfd=open(wmname,O_RDWR))<0||winit(wmfd)) return -1;
    wdfltpos(wmfd,5,&x,&y,&ix,&iy,name);
    wmpathmake("WMDIR",name,path);
    wgetscreen(wmfd,&sw,&sh,&dep,&colors,&sfkh);
    RW=W; RH=H; if(RW>sw-32) RW=W=sw-32; if(RH>sh-64) RH=H=sh-64;
    if(W<200||H<220) return -1;
    x=(sw-W)/2; y=(sh-H)/2;
    if(wcreate_graphics(wmfd,path,x,y,W,H,RW,RH,FALSE,TRUE)) return -1;
    wminquire(wmfd,"WMDRIVER",driver);
    if((gd=gopen(path,OUTDEV,driver,0))<0||winit(gd)) return -1;
    wautodestroy(gd,1); wrecover(gd,1);
    mapping_mode(gd,TRUE); clip_indicator(gd,CLIP_TO_RECT); palette();
    wsetlabel(gd,"W9 Power Tiles - 4096"); wsetecho(gd,3,0,0,FALSE);
    if((wd=open(path,O_RDWR|O_NDELAY))<0||winit(wd)||wgskbd(wd,2)<0) return -1;
    flags=fcntl(wd,F_GETFL,0);
    if(flags<0||fcntl(wd,F_SETFL,flags|O_NDELAY)<0) return -1;
    raster=(unsigned char *)malloc((unsigned int)((long)RW*RH)); if(!raster) return -1;
    wscroll_set(gd,SCROLLBAR_H|SCROLLBAR_V,SCROLLBAR_USERMODE);
    wtop(gd,TRUE); wselect(gd,TRUE);
    return 0;
}
static void event(p)
struct event_code *p;
{
    int c=p->control_byte,k=p->data_byte,d = -1,x,y,w,h,dx,dy,rw,rh;
    if(debug) { printf("event %x %d %d %d %d\n",c,k,p->event_byte,p->x,p->y); fflush(stdout); }
    if(c&K_EVENT) {
        switch(p->event_byte) {
        case K_DESTROY: dead=1; alive=0; break;
        case K_REPAINT: case K_ICON_EXP: redraw(); break;
        case K_SIZE_LR_CT:
            if(!wgetcoords(gd,&x,&y,&w,&h,&dx,&dy,&rw,&rh)&&w>0&&h>0&&w<=RW&&h<=RH) { W=w; H=h; redraw(); }
            break;
        case K_BUTTON: if(!(c&K_UP)) { wtop(gd,TRUE); wselect(gd,TRUE); } break;
        }
        return;
    }
    if(c&K_UP) return;
    if(c&K_SPECIAL) {
        switch(k) {
        case K_LEFT_ARROW: d=LEFT; break;
        case K_RIGHT_ARROW: d=RIGHT; break;
        case K_UP_ARROW: d=UP; break;
        case K_DOWN_ARROW: d=DOWN; break;
        }
    } else {
        if((c&K_CONTROL_B)&&k>=64&&k<128) k&=31;
        if(k=='q'||k=='Q'||k==17) { alive=0; return; }
        if(k=='n'||k=='N') { restart(&game,next(&game)); redraw(); return; }
    }
    if(d>=0 && move(&game,d)) {
        if(debug) { printf("move %d score %ld\n",d,game.score); fflush(stdout); }
        redraw();
    }
}
int main(argc,argv)
int argc; char **argv;
{
    struct event_code packets[25]; struct timeval tv;
    int n,i;
    if(argc>1&&!strcmp(argv[1],"-test")) return tests();
    debug=getenv("POWER_DEBUG")!=0;
    restart(&game,(unsigned long)time((long *)0)+getpid());
    signal(SIGINT,stop); signal(SIGTERM,stop);
    if(openwin()<0) { perror("Windows/9000"); closewin(); return 1; }
    redraw();
    while(alive) {
        n=winput_read(wd,packets,25);
        for(i=0;i<n&&alive;i++) event(&packets[i]);
        if(alive)w9wait(wd,W9_IDLE,n);
    }
    closewin(); return 0;
}
#endif
