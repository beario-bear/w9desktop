/* Standalone indexed-pixel analogue clock renderer. K&R C, integer only.
 * Angles are tenths of a degree clockwise from twelve o'clock. */
#include <string.h>
#include "clockface.h"
static int sine[60]={0, 1045, 2079, 3090, 4067, 5000, 5878, 6691, 7431, 8090, 8660, 9135, 9511, 9781, 9945, 10000, 9945, 9781, 9511, 9135, 8660, 8090, 7431, 6691, 5878, 5000, 4067, 3090, 2079, 1045, 0, -1045, -2079, -3090, -4067, -5000, -5878, -6691, -7431, -8090, -8660, -9135, -9511, -9781, -9945, -10000, -9945, -9781, -9511, -9135, -8660, -8090, -7431, -6691, -5878, -5000, -4067, -3090, -2079, -1045};
static int sin10(a)
int a;
{
    int i,f;
    a%=3600; if(a<0) a+=3600;
    i=a/60; f=a%60;
    return (int)(((long)sine[i]*(60-f)+(long)sine[(i+1)%60]*f)/60);
}
static int scale(n,s)
int n,s;
{
    long v=(long)n*s;
    return (int)((v+(v<0?-5000:5000))/10000);
}
void cf_point(c,a,r,x,y)
Canvas *c;
int a,r,*x,*y;
{
    *x=c->cx+scale(r,sin10(a));
    *y=c->cy-scale(r,sin10(a+900));
}
void cf_init(c,p,w,h)
Canvas *c;
unsigned char *p;
int w,h;
{
    c->pixels=p; c->w=w; c->h=h;
    c->cx=w/2; c->cy=h/2; c->r=(w<h?w:h)/2-5;
    if(c->r<1) c->r=1;
    c->left=w; c->top=h; c->right= -1; c->bottom= -1;
}
static void span(c,x,y,n,col)
Canvas *c;
int x,y,n,col;
{
    if(y<0||y>=c->h||n<1) return;
    if(x<0) { n+=x; x=0; }
    if(x+n>c->w) n=c->w-x;
    if(n<1) return;
    memset((char *)c->pixels+(long)y*c->w+x,col,n);
    if(x<c->left) c->left=x;
    if(y<c->top) c->top=y;
    if(x+n-1>c->right) c->right=x+n-1;
    if(y>c->bottom) c->bottom=y;
}
static void dot(c,x,y,col)
Canvas *c;
int x,y,col;
{ span(c,x,y,1,col); }
static int ab(v)
int v;
{ return v<0?-v:v; }
static void line(c,x,y,u,v,col)
Canvas *c;
int x,y,u,v,col;
{
    int dx=ab(u-x),dy=ab(v-y),sx=x<u?1:-1,sy=y<v?1:-1,e=dx-dy,d;
    for(;;) {
        dot(c,x,y,col);
        if(x==u&&y==v) break;
        d=2*e;
        if(d> -dy) { e-=dy; x+=sx; }
        if(d<dx) { e+=dx; y+=sy; }
    }
}
static void disk(c,x,y,r,col)
Canvas *c;
int x,y,r,col;
{
    int i,j=0;
    long rr=(long)r*r;
    for(i=r;i>=0;i--) {
        while((long)(j+1)*(j+1)+(long)i*i<=rr) j++;
        span(c,x-j,y+i,2*j+1,col);
        if(i) span(c,x-j,y-i,2*j+1,col);
    }
}
static void polygon(c,x,y,n,fill,ink)
Canvas *c;
int *x,*y,n,fill,ink;
{
    int lo=y[0],hi=y[0],i,j,t,l,r,k,v;
    for(i=1;i<n;i++) {
        if(y[i]<lo) lo=y[i]; if(y[i]>hi) hi=y[i];
    }
    for(t=lo;t<=hi;t++) {
        l=c->w; r= -1;
        for(i=0;i<n;i++) {
            j=(i+1)%n;
            if(y[i]==y[j]) {
                if(t!=y[i]) continue;
                if(x[i]<l) l=x[i]; if(x[i]>r) r=x[i];
                if(x[j]<l) l=x[j]; if(x[j]>r) r=x[j];
                continue;
            }
            if((t<y[i]&&t<y[j])||(t>y[i]&&t>y[j])) continue;
            v=x[i]+(long)(x[j]-x[i])*(t-y[i])/(y[j]-y[i]);
            if(v<l) l=v; if(v>r) r=v;
        }
        if(r>=l) span(c,l,t,r-l+1,fill);
    }
    for(k=0;k<n;k++) {
        j=(k+1)%n;
        line(c,x[k],y[k],x[j],y[j],ink);
    }
}
void cf_face(c,p)
Canvas *c;
ClockColors *p;
{
    int i,x,y,u,v,r=c->r;
    memset((char *)c->pixels,p->bg,(long)c->w*c->h);
    disk(c,c->cx,c->cy,r,p->ink);
    disk(c,c->cx,c->cy,r-1,p->face);
    if(r<8) return;
    for(i=0;i<60;i++) {
        cf_point(c,i*60,r*94/100,&u,&v);
        cf_point(c,i*60,r*(i%5?88:80)/100,&x,&y);
        line(c,x,y,u,v,p->ink);
        if(!(i%5)&&r>=55) {
            cf_point(c,i*60+5,r*80/100,&x,&y);
            cf_point(c,i*60+5,r*94/100,&u,&v);
            line(c,x,y,u,v,p->ink);
        }
    }
}
static void hand(c,a,len,w,tail,col,ink)
Canvas *c;
int a,len,w,tail,col,ink;
{
    int x[4],y[4],sx,sy;
    cf_point(c,a,len,&x[0],&y[0]);
    cf_point(c,a+1800,tail,&x[2],&y[2]);
    cf_point(c,a+900,w,&sx,&sy);
    x[1]=sx; y[1]=sy;
    cf_point(c,a-900,w,&x[3],&y[3]);
    polygon(c,x,y,4,col,ink);
}
void cf_hands(c,p,h,m,s)
Canvas *c;
ClockColors *p;
int h,m,s;
{
    int r=c->r,x,y,u,v,hw=r/13,mw=r/21,hub=r/25;
    if(hw<1) hw=1; if(mw<1) mw=1; if(hub<1) hub=1;
    hand(c,((h%12)*3600+m*60+s)/12,r*51/100,hw,r/10,p->hour,p->ink);
    hand(c,m*60+s,r*73/100,mw,r/8,p->minute,p->ink);
    cf_point(c,s*60,r*85/100,&x,&y);
    cf_point(c,s*60+1800,r/6,&u,&v);
    line(c,u,v,x,y,p->second);
    if(r>=80) {
        cf_point(c,s*60+5,r*85/100,&x,&y);
        cf_point(c,s*60+1805,r/6,&u,&v);
        line(c,u,v,x,y,p->second);
    }
    disk(c,c->cx,c->cy,hub+1,p->ink);
    disk(c,c->cx,c->cy,hub,p->second);
}
