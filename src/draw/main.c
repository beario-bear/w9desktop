/* W9 Draw: retained vector objects, native Windows/9000, K&R C. */
#include "w9wait.h"
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <signal.h>
#include <math.h>
#include <starbase.c.h>
#include <window.h>
#include "w9files.h"
#include "glyphs.h"
#include "w9reg.h"
#include "w9font.h"
static int textsize=W9F_DEFAULT;
#define MAXOBJ 512
#define PW 640
#define PH 400
#define CX 124
#define CY 42
#define WW 780
#define HH 472
#define LINE 1
#define BOX 2
#define OVAL 3
#define CIRC 4
#define TEXT 5
#define PATH 6
#define SPLINE 7
#define NPTS 256
#define MOPEN 1
#define MSAVE 2
#define MEPS 3
#define MTEXT 4
#define MNEW 5
#define MQUIT 6
typedef struct {int type,x,y,X,Y,col,fill;char text[65];int np,closed,size,smode;short px[NPTS],py[NPTS],lx[NPTS],ly[NPTS],rx[NPTS],ry[NPTS],sf[NPTS];} Obj;
static Obj ob[MAXOBJ],old[MAXOBJ],loadbuf[MAXOBJ],preview;
static int count,oldcount,hasundo,changed,oldchanged,chosen= -1,tool=1,ink,filled,drag,ax,ay;
static int creating,knots,kx[NPTS],ky[NPTS];
static int mode,again,alive=1,dirty=1,band,handle;
static Obj shown;
static int W=WW,H=HH,gd= -1,wd= -1,wmfd= -1,font= -1,colors,black,white,chrome,gray,cc[12];
static int rgb[256][3];
static W9Files selector;
static int zoom=100,fit=1,panx,pany,ox=CX,oy=CY,vc,vr,vw=PW,vh=PH,clipping;
static int RW,RH;
static int sx(x) int x;{return ox+(long)x*zoom/100;}
static int sy(y) int y;{return oy+(long)y*zoom/100;}
static int ux(x) int x;{return ((long)(x-ox)*100+zoom/2)/zoom;}
static int uy(y) int y;{return ((long)(y-oy)*100+zoom/2)/zoom;}

static unsigned long inks[12]={0x000000L,0xffffffL,0xab343bL,0x2059adL,0x327d45L,0xe0bd2fL,0x8949a7L,0x259da8L,0x885633L,0xec8830L,0x777777L,0xe7a0b7L};
static char filename[192]="drawing.w9d",entry[192],status[100]="Drag to draw a line; Select to move objects.";
static char *tools[6]={"Select","Line","Box","Oval","Circle","Text"};
static char *bar[8]={"New","Open","Save As","EPS","Undo","Delete","Copy","Quit"};
static void stop(){alive=0;}
static int mn(a,b) int a,b;{return a<b?a:b;}
static int mx(a,b) int a,b;{return a>b?a:b;}
static int bound(a,b,c) int a,b,c;{return a<b?b:a>c?c:a;}
static void layout(){
 int pw,ph;
 vw=mx(1,W-CX-22);vh=mx(1,H-CY-48);
 if(fit)zoom=mx(1,mn((long)vw*100/PW,(long)vh*100/PH));
 pw=PW*zoom/100;ph=PH*zoom/100;
 panx=bound(panx,0,mx(0,pw-vw));pany=bound(pany,0,mx(0,ph-vh));
 ox=CX+mx(0,(vw-pw)/2)-panx;oy=CY+mx(0,(vh-ph)/2)-pany;
 vc=CX+vw-1;vr=CY+vh-1;
}
static void changezoom(n) int n;{
 int x=ux(CX+vw/2),y=uy(CY+vh/2);
 fit=0;zoom=bound(n,10,400);panx=(long)x*zoom/100-vw/2;pany=(long)y*zoom/100-vh/2;layout();dirty=1;
}
static void say(s) char *s;{strncpy(status,s,99);status[99]=0;dirty=1;}
static void snapshot(){memcpy((char *)old,(char *)ob,count*sizeof(Obj));oldcount=count;oldchanged=changed;hasundo=1;}
static void undo(){if(!hasundo){say("Nothing to undo");return;}count=oldcount;memcpy((char *)ob,(char *)old,count*sizeof(Obj));changed=oldchanged;hasundo=0;chosen= -1;say("Undone");}
static int add(p) Obj *p;{
  if(count>=MAXOBJ){say("Object limit reached");return 0;}
  snapshot();ob[count]=*p;chosen=count++;changed=1;return 1;
}
static void del(){int i;if(chosen<0||chosen>=count){say("Select an object first");return;}
  snapshot();for(i=chosen;i<count-1;i++)ob[i]=ob[i+1];count--;chosen= -1;changed=1;say("Object deleted");}
static void duplicate(){Obj p;int dx,dy;if(chosen<0||chosen>=count){say("Select an object first");return;}
  p=ob[chosen];dx=mn(12,PW-1-mx(p.x,p.X));dy=mn(12,PH-1-mx(p.y,p.Y));
  p.x+=dx;p.X+=dx;p.y+=dy;p.Y+=dy;if(add(&p))say("Object copied");}
static int sane(p) Obj *p;{
  return p->type>=LINE&&p->type<=SPLINE&&p->col>=0&&p->col<12&&p->fill>=0&&p->fill<=1&&
    p->x>=0&&p->x<PW&&p->X>=0&&p->X<PW&&p->y>=0&&p->y<PH&&p->Y>=0&&p->Y<PH;
}
static FILE *tempout(path,tmp) char *path,*tmp;{
  char *slash=strrchr(path,'/');int n=slash?slash-path+1:0,fd;
  if(n>=190)return (FILE *)0;
  if(n)memcpy(tmp,path,n);sprintf(tmp+n,".w9%ld",(long)getpid());
  fd=open(tmp,O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0)return (FILE *)0;
  return fdopen(fd,"w");
}
static int finishout(f,tmp,path) FILE *f;char *tmp,*path;{
  int bad=ferror(f);if(fclose(f)!=0)bad=1;
  if(!bad&&rename(tmp,path)==0)return 1;
  unlink(tmp);return 0;
}
static int savefile(path) char *path;{
  FILE *f;int i,j;Obj *p;char tmp[220];
  if((f=tempout(path,tmp))==0)return 0;
  fprintf(f,"W9DRAW 4 %d\n",count);
  for(i=0;i<count;i++){p=&ob[i];
    fprintf(f,"%d %d %d %d %d %d %d\n%s\n",p->type,p->x,p->y,p->X,p->Y,p->col,p->fill,p->text);
    fprintf(f,"%d %d %d %d\n",p->np,p->closed,p->size,p->smode);
    for(j=0;j<p->np;j++)fprintf(f,"%d %d %d %d %d %d %d\n",(int)p->px[j],(int)p->py[j],(int)p->lx[j],(int)p->ly[j],(int)p->rx[j],(int)p->ry[j],(int)p->sf[j]);}
  return finishout(f,tmp,path);
}
static int readfile(path) char *path;{
  FILE *f;int n,i,v,j,a,b,lx,ly,rx,ry,sf;char line[180],tag[16],*nl;Obj *p;
  if((f=fopen(path,"r"))==0)return 0;
  if(!fgets(line,sizeof(line),f)||sscanf(line,"%15s %d %d",tag,&v,&n)!=3||strcmp(tag,"W9DRAW")||(v!=1&&v!=2&&v!=3&&v!=4)||n<0||n>MAXOBJ){fclose(f);return 0;}
  for(i=0;i<n;i++){p=&loadbuf[i];memset((char *)p,0,sizeof(Obj));
    if(!fgets(line,sizeof(line),f)||sscanf(line,"%d %d %d %d %d %d %d",&p->type,&p->x,&p->y,&p->X,&p->Y,&p->col,&p->fill)!=7||!sane(p)||!fgets(line,sizeof(line),f)){fclose(f);return 0;}
    nl=strchr(line,'\n');if(!nl||nl-line>64){fclose(f);return 0;}*nl=0;strcpy(p->text,line);
    p->size=W9F_DEFAULT;
    if(v>=2){if(!fgets(line,sizeof(line),f)||sscanf(line,"%d %d %d %d",&p->np,&p->closed,&p->size,&p->smode)!=(v==4?4:v==3?3:2)||p->smode<0||p->smode>3||p->size<0||p->size>=W9FS||p->np<0||p->np>NPTS){fclose(f);return 0;}
      for(j=0;j<p->np;j++){lx=ly=rx=ry=sf=0;if(!fgets(line,sizeof(line),f)||sscanf(line,"%d %d %d %d %d %d %d",&a,&b,&lx,&ly,&rx,&ry,&sf)!=(v==4?7:2)||a<0||a>1000||b<0||b>1000||lx<0||lx>1000||ly<0||ly>1000||rx<0||rx>1000||ry<0||ry>1000||sf< -1000||sf>1000){fclose(f);return 0;}p->px[j]=a;p->py[j]=b;p->lx[j]=lx;p->ly[j]=ly;p->rx[j]=rx;p->ry[j]=ry;p->sf[j]=sf;}}
    if((p->type==PATH||p->type==SPLINE)&&p->np<2){fclose(f);return 0;}
  }
  fclose(f);snapshot();count=n;memcpy((char *)ob,(char *)loadbuf,n*sizeof(Obj));chosen= -1;changed=0;return 1;
}
static int pathx(p,i) Obj *p;int i;{return p->x+(long)(p->X-p->x)*p->px[i]/1000;}
static int pathy(p,i) Obj *p;int i;{return p->y+(long)(p->Y-p->y)*p->py[i]/1000;}
/* Retained spline knots: handle points use the same normalized coordinate
 * system as the knots. Closed splines wrap; open ends use clamped neighbours.
 * FIG 3.0/3.1 cubic controls retained; FIG 3.2 X-splines approximate using
 * the retained sign/weight of the original shape factors. */
#define SAMPLES (NPTS*8+1)
static int cvx[SAMPLES],cvy[SAMPLES];
static double scalex(p,v) Obj *p;int v;{return p->x+(p->X-p->x)*v/1000.0;}
static double scaley(p,v) Obj *p;int v;{return p->y+(p->Y-p->y)*v/1000.0;}
static int neighbour(p,i) Obj *p;int i;{if(p->closed)return (i+p->np)%p->np;return bound(i,0,p->np-1);}
static double anchorcoord(p,i,axis) Obj *p;int i,axis;{
 double v,a,b,f;int j,k;
 v=axis?scaley(p,p->py[i]):scalex(p,p->px[i]);
 if(p->smode!=1&&p->smode!=3)return v;
 if(!p->closed&&(i==0||i==p->np-1))return v;
 j=neighbour(p,i-1);k=neighbour(p,i+1);
 a=axis?scaley(p,p->py[j]):scalex(p,p->px[j]);b=axis?scaley(p,p->py[k]):scalex(p,p->px[k]);
 f=p->smode==1?1.0:mx(0,p->sf[i])/1000.0;
 return v+f*(a+b-2*v)/6.0;
}
static double tangent(p,i,axis) Obj *p;int i,axis;{
 double a,b,f;int j=neighbour(p,i-1),k=neighbour(p,i+1);
 a=anchorcoord(p,j,axis);b=anchorcoord(p,k,axis);
 f=p->smode==3?fabs((double)p->sf[i])/1000.0:1.0;
 return (b-a)*0.5*f;
}
static double cubic(a,b,c,d,t) double a,b,c,d,t;{double u=1-t;return u*u*u*a+3*u*u*t*b+3*u*t*t*c+t*t*t*d;}
static int curve(p) Obj *p;{
 int i,j,k,n=0,seg=p->closed?p->np:p->np-1;double x,y,X,Y,a,b,c,d,t;
 for(i=0;i<seg;i++){j=(i+1)%p->np;x=anchorcoord(p,i,0);X=anchorcoord(p,j,0);y=anchorcoord(p,i,1);Y=anchorcoord(p,j,1);
 if(p->smode==2){a=scalex(p,p->rx[i]);b=scalex(p,p->lx[j]);c=scaley(p,p->ry[i]);d=scaley(p,p->ly[j]);}
 else {a=x+tangent(p,i,0)/3;b=X-tangent(p,j,0)/3;c=y+tangent(p,i,1)/3;d=Y-tangent(p,j,1)/3;}
 for(k=0;k<8;k++){t=k/8.0;cvx[n]=bound((int)(cubic(x,a,b,X,t)+.5),0,PW-1);cvy[n++]=bound((int)(cubic(y,c,d,Y,t)+.5),0,PH-1);}
 }
 j=p->closed?0:p->np-1;cvx[n]=(int)anchorcoord(p,j,0);cvy[n++]=(int)anchorcoord(p,j,1);return n;
}
static int exporteps(path) char *path;{
  FILE *f;int i,j,x,y,X,Y;double r,g,b,rx,ry;int m;Obj *p;unsigned long co;char tmp[220];
  if((f=tempout(path,tmp))==0)return 0;
  fprintf(f,"%%!PS-Adobe-3.0 EPSF-3.0\n%%%%BoundingBox: 0 0 %d %d\n%%%%Creator: W9 Draw\n1 setlinewidth\n",PW,PH);
  fprintf(f,"newpath 0 0 moveto %d 0 lineto %d %d lineto 0 %d lineto closepath clip newpath\n",PW,PW,PH,PH);
  for(i=0;i<count;i++){p=&ob[i];co=inks[p->col];r=((co>>16)&255)/255.0;g=((co>>8)&255)/255.0;b=(co&255)/255.0;
    fprintf(f,"%.3f %.3f %.3f setrgbcolor\n",r,g,b);
    x=mn(p->x,p->X);X=mx(p->x,p->X);y=PH-1-mx(p->y,p->Y);Y=PH-1-mn(p->y,p->Y);
    if(p->type==LINE)fprintf(f,"newpath %d %d moveto %d %d lineto stroke\n",p->x,PH-1-p->y,p->X,PH-1-p->Y);
    else if(p->type==BOX)fprintf(f,"newpath %d %d moveto %d %d lineto %d %d lineto %d %d lineto closepath %s\n",x,y,X,y,X,Y,x,Y,p->fill?"fill":"stroke");
    else if(p->type==SPLINE){m=curve(p);fprintf(f,"newpath %d %d moveto\n",cvx[0],PH-1-cvy[0]);for(j=1;j<m;j++)fprintf(f,"%d %d lineto\n",cvx[j],PH-1-cvy[j]);if(p->closed)fprintf(f,"closepath\n");fprintf(f,"%s\n",p->fill&&p->closed?"fill":"stroke");}
    else if(p->type==PATH){fprintf(f,"newpath %d %d moveto\n",pathx(p,0),PH-1-pathy(p,0));for(j=1;j<p->np;j++)fprintf(f,"%d %d lineto\n",pathx(p,j),PH-1-pathy(p,j));if(p->closed)fprintf(f,"closepath\n");fprintf(f,"%s\n",p->fill?"fill":"stroke");}
    else if(p->type==TEXT){
      fprintf(f,"/Courier findfont %d scalefont setfont %d %d moveto (",w9fh[p->size]*3/4,p->x,PH-w9fh[p->size]*3/4-p->y);
      for(j=0;p->text[j];j++){if(strchr("()\\",p->text[j]))fputc('\\',f);fputc(p->text[j],f);}fprintf(f,") show\n");
    }else{
      rx=(X-x)/2.0;ry=(Y-y)/2.0;if(rx<0.5)rx=0.5;if(ry<0.5)ry=0.5;
      fprintf(f,"matrix currentmatrix %.2f %.2f translate %.2f %.2f scale newpath 0 0 1 0 360 arc closepath setmatrix %s\n",(x+X)/2.0,(y+Y)/2.0,rx,ry,p->fill?"fill":"stroke");
    }
  }
  fprintf(f,"showpage\n%%%%EOF\n");return finishout(f,tmp,path);
}

/* FIG 3.0/3.1: retained paths; splines sampled into editable vector paths. */
static int depths[MAXOBJ],figwarn;
static double fac[NPTS];
static double fx[NPTS],fy[NPTS],lx[NPTS],ly[NPTS],rxp[NPTS],ryp[NPTS],vx[NPTS],vy[NPTS];
static unsigned long figcolors[544];
static int figcol(n) int n;{
  unsigned long v;long z,best=0x7fffffffL;int i,r,g,b,dr,dg,db,k=0;
  if(n<0||n>=544)n=0;v=figcolors[n];r=(v>>16)&255;g=(v>>8)&255;b=v&255;
  for(i=0;i<12;i++){dr=r-((inks[i]>>16)&255);dg=g-((inks[i]>>8)&255);db=b-(inks[i]&255);
    z=(long)dr*dr+(long)dg*dg+(long)db*db;if(z<best){best=z;k=i;}}return k;
}
static void figbounds(p,n) Obj *p;int n;{
  double x,X,y,Y;int i; x=X=vx[0];y=Y=vy[0];
  for(i=1;i<n;i++){if(vx[i]<x)x=vx[i];if(vx[i]>X)X=vx[i];if(vy[i]<y)y=vy[i];if(vy[i]>Y)Y=vy[i];}
  p->x=(int)floor(x);p->X=(int)ceil(X);p->y=(int)floor(y);p->Y=(int)ceil(Y);p->np=n;
  for(i=0;i<n;i++){p->px[i]=p->X==p->x?0:bound((int)(1000*(vx[i]-p->x)/(p->X-p->x)+0.5),0,1000);
    p->py[i]=p->Y==p->y?0:bound((int)(1000*(vy[i]-p->y)/(p->Y-p->y)+0.5),0,1000);}
}
static int figline(f,b) FILE *f;char *b;{
  while(fgets(b,2048,f)){if(b[0]!='#'&&b[0]!='\n'&&b[0]!='\r')return 1;}return 0;
}
static int figread(path) char *path;{
  FILE *f;char b[2048],*q,*e;double a[32],u,t,z,theta,ang,rad,scale,dx,dy,start,mid,end,twopi=6.283185307;
  int i,j,k,m,n,np,sub,code,closed,depth,nc,step,segm,af,ab,res,rev,x,Y,l,r,top,bot;Obj *p,tmp;
  static unsigned long base[32]={0,0xff,0xff00,0xffff,0xff0000,0xff00ff,0xffff00,0xffffff,0x000090,0x0000b0,0x0000d0,0x87ceff,0x009000,0x00b000,0x00d000,0x009090,0x00b0b0,0x00d0d0,0x900000,0xb00000,0xd00000,0x900090,0xb000b0,0xd000d0,0x803000,0xa04000,0xc06000,0xff8080,0xffa0a0,0xffc0c0,0xffe0e0,0xffd700};
  f=fopen(path,"r");if(!f)return 0;
  n=0;code=0;if(!fgets(b,sizeof(b),f)||strncmp(b,"#FIG 3.",7)||(b[7]!='0'&&b[7]!='1'&&b[7]!='2'))goto bad;
  rev=b[7]-'0';res=0;
  while(figline(f,b)){if(sscanf(b,"%d %d",&res,&i)==2&&res>=10&&i==2)break;}
  if(res<10)goto bad;
  for(i=0;i<544;i++)figcolors[i]=i<32?base[i]:0;
  n=0;figwarn=0;code=0;
  while(figline(f,b)){
    q=b;for(m=0;m<32;m++){if(m==13&&(int)a[0]==4)break;a[m]=strtod(q,&e);if(e==q)break;if(a[m]>1000000||a[m]<-1000000)goto bad;q=e;}
    if(m<1)continue;code=(int)a[0];
    if(code==6||code== -6)continue;
    if(code==0){unsigned long rgb;int ci;if(sscanf(b,"%d %d #%lx",&i,&ci,&rgb)==3&&ci>=32&&ci<544)figcolors[ci]=rgb;continue;}
    if(n>=MAXOBJ)goto bad;
    p=&loadbuf[n];memset((char *)p,0,sizeof(*p));sub=(int)a[1];
    if(code==4){
      if(m<13)goto bad; /* reparse exactly 13 fields, including numeric text */
      q=b;for(i=0;i<13;i++){strtod(q,&e);q=e;}if(*q==' '||*q=='\t')q++;
      for(i=0;i<64&&q[i]&&q[i]!='\n'&&q[i]!=1&&strncmp(q+i,"\\001",4);i++)p->text[i]=q[i];
      p->text[i]=0;p->type=TEXT;p->size=W9F_DEFAULT;p->col=figcol((int)a[2]);depths[n]=(int)a[3];
      p->x=(int)(a[11]-a[10]*(sub==1?0.5:sub==2?1.0:0.0));p->y=(int)(a[12]-a[9]);p->X=p->x+(int)a[10];p->Y=(int)a[12];n++;continue;
    }
    if(m<10)goto bad;
    p->col=figcol((int)(a[8]>=0?a[5]:a[4]));p->fill=a[8]>=0;depths[n]=(int)a[6];
    if(code==1){
      if(m<20)goto bad;
      if(fabs(a[11])<0.0001){p->type=sub>=3?CIRC:OVAL;p->x=(int)(a[12]-fabs(a[14]));p->X=(int)(a[12]+fabs(a[14]));p->y=(int)(a[13]-fabs(a[15]));p->Y=(int)(a[13]+fabs(a[15]));}
      else {p->type=PATH;p->closed=1;for(i=0;i<64;i++){t=twopi*i/64;u=a[14]*cos(t);z=a[15]*sin(t);vx[i]=a[12]+u*cos(a[11])+z*sin(a[11]);vy[i]=a[13]-u*sin(a[11])+z*cos(a[11]);}figbounds(p,64);}
      n++;continue;
    }
    if(code==5){
      if(m<22)goto bad;af=(int)a[12];ab=(int)a[13];
      if(af&&!figline(f,b))goto bad;if(ab&&!figline(f,b))goto bad;
      if(af||ab)figwarn++;
      start=atan2(a[17]-a[15],a[16]-a[14]);mid=atan2(a[19]-a[15],a[18]-a[14]);end=atan2(a[21]-a[15],a[20]-a[14]);
      while(mid<start)mid+=twopi;while(end<start)end+=twopi;if(mid>end)end-=twopi;
      rad=sqrt((a[16]-a[14])*(a[16]-a[14])+(a[17]-a[15])*(a[17]-a[15]));
      for(i=0;i<=48;i++){theta=start+(end-start)*i/48;vx[i]=a[14]+rad*cos(theta);vy[i]=a[15]+rad*sin(theta);}
      np=49;p->type=PATH;p->closed=sub==0||p->fill;if(sub==0){vx[np]=a[14];vy[np++]=a[15];}figbounds(p,np);n++;continue;
    }
    if(code!=2&&code!=3)goto bad;
    if(code==2){if(m<16)goto bad;af=(int)a[13];ab=(int)a[14];np=(int)a[15];closed=sub!=1;}
    else {if(m<14)goto bad;af=(int)a[11];ab=(int)a[12];np=(int)a[13];closed=sub&1;}
    if(np<1||np>NPTS)goto bad;
    if(af&&!figline(f,b))goto bad;if(ab&&!figline(f,b))goto bad;if(af||ab)figwarn++;
    if(code==2&&sub==5){if(!figline(f,b))goto bad;figwarn++;p->fill=0;}
    for(i=0;i<np;i++){if(fscanf(f,"%lf %lf",&fx[i],&fy[i])!=2||fabs(fx[i])>1000000||fabs(fy[i])>1000000)goto bad;}
    if(code==3&&rev<2&&sub>=2){for(i=0;i<np;i++)if(fscanf(f,"%lf %lf %lf %lf",&lx[i],&ly[i],&rxp[i],&ryp[i])!=4)goto bad;}
    if(code==3&&rev==2){for(i=0;i<np;i++)if(fscanf(f,"%lf",&fac[i])!=1||fac[i]< -1.0||fac[i]>1.0)goto bad;figwarn++;}
    fgets(b,sizeof(b),f);
    p->type=PATH;p->closed=closed;
    if(code==2){for(i=0;i<np;i++){vx[i]=fx[i];vy[i]=fy[i];}if(np==1){vx[1]=vx[0];vy[1]=vy[0];np=2;}figbounds(p,np);}
    else{
      if(np<2)goto bad;
      p->type=SPLINE;p->smode=rev==2?3:sub>=2?2:1;
      for(i=0;i<np;i++){vx[i]=fx[i];vy[i]=fy[i];}
      figbounds(p,np);
      if(p->smode==2){
       for(i=0;i<np;i++){
        if(fabs(lx[i])>1000000||fabs(ly[i])>1000000||fabs(rxp[i])>1000000||fabs(ryp[i])>1000000)goto bad;
        p->x=mn(p->x,(int)floor(lx[i]));p->x=mn(p->x,(int)floor(rxp[i]));p->X=mx(p->X,(int)ceil(lx[i]));p->X=mx(p->X,(int)ceil(rxp[i]));
        p->y=mn(p->y,(int)floor(ly[i]));p->y=mn(p->y,(int)floor(ryp[i]));p->Y=mx(p->Y,(int)ceil(ly[i]));p->Y=mx(p->Y,(int)ceil(ryp[i]));
       }
      }
      for(i=0;i<np;i++){
       p->px[i]=bound((int)(1000*(fx[i]-p->x)/mx(1,p->X-p->x)+0.5),0,1000);
       p->py[i]=bound((int)(1000*(fy[i]-p->y)/mx(1,p->Y-p->y)+0.5),0,1000);
       if(p->smode==2){
        p->lx[i]=bound((int)(1000*(lx[i]-p->x)/mx(1,p->X-p->x)+0.5),0,1000);
        p->ly[i]=bound((int)(1000*(ly[i]-p->y)/mx(1,p->Y-p->y)+0.5),0,1000);
        p->rx[i]=bound((int)(1000*(rxp[i]-p->x)/mx(1,p->X-p->x)+0.5),0,1000);
        p->ry[i]=bound((int)(1000*(ryp[i]-p->y)/mx(1,p->Y-p->y)+0.5),0,1000);
       }
       if(p->smode==3)p->sf[i]=(int)(fac[i]*1000.0);
      }
    }
    n++;
  }
  fclose(f);if(!n)return 0;
  l=top=1000001;r=bot= -1000001;
  for(i=0;i<n;i++){p=&loadbuf[i];l=mn(l,p->x);top=mn(top,p->y);r=mx(r,p->X);bot=mx(bot,p->Y);}
  dx=(double)(PW-40)/mx(1,r-l);dy=(double)(PH-40)/mx(1,bot-top);scale=dx<dy?dx:dy;
  for(i=0;i<n;i++){p=&loadbuf[i];p->x=bound(20+(int)((p->x-l)*scale),0,PW-1);p->X=bound(20+(int)((p->X-l)*scale),0,PW-1);
    p->y=bound(20+(int)((p->y-top)*scale),0,PH-1);p->Y=bound(20+(int)((p->Y-top)*scale),0,PH-1);
    if(p->type==TEXT){p->X=mn(PW-1,p->x+w9fw[p->size]*strlen(p->text));p->Y=mn(PH-1,p->y+w9fh[p->size]-1);}}
  for(i=1;i<n;i++){tmp=loadbuf[i];depth=depths[i];for(j=i;j>0&&depths[j-1]<depth;j--){loadbuf[j]=loadbuf[j-1];depths[j]=depths[j-1];}loadbuf[j]=tmp;depths[j]=depth;}
  snapshot();count=n;memcpy((char *)ob,(char *)loadbuf,n*sizeof(Obj));chosen= -1;changed=1;return 1;
bad:
  fprintf(stderr,"FIG: unsupported or malformed object %d code %d near %.100s\n",n,code,b);
  fclose(f);return 0;
}
static int openfile(path) char *path;{
  FILE *f;char b[16];f=fopen(path,"r");if(!f)return 0;
  if(!fgets(b,sizeof(b),f)){fclose(f);return 0;}fclose(f);
  if(!strncmp(b,"#FIG ",5))return figread(path)?2:0;
  return readfile(path);
}

static int near(v) unsigned long v;{
  int r,g,b,i,dr,dg,db,best=0;long d,bd=0x7fffffffL;
  r=(v>>16)&255;g=(v>>8)&255;b=v&255;
  for(i=0;i<colors;i++){dr=r-rgb[i][0];dg=g-rgb[i][1];db=b-rgb[i][2];d=(long)dr*dr*2+(long)dg*dg*4+(long)db*db;if(d<bd){bd=d;best=i;if(!d)break;}}return best;
}
static void palette(){
  float c[256][3];int i,j;inquire_color_table(gd,0,colors,c);
  for(i=0;i<colors;i++)for(j=0;j<3;j++)rgb[i][j]=(int)(c[i][j]*255+0.5);
  black=near(0L);white=near(0xffffffL);chrome=near(0xddddddL);gray=near(0x888888L);
  if(black==white){black=0;white=1;}if(chrome==black)chrome=white;
  for(i=0;i<12;i++)cc[i]=near(inks[i]);
}
static void rect(x,y,w,h,c) int x,y,w,h,c;{
  if(clipping){if(x<CX){w-=CX-x;x=CX;}if(y<CY){h-=CY-y;y=CY;}if(x+w>vc+1)w=vc+1-x;if(y+h>vr+1)h=vr+1-y;}
  if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}if(x+w>W)w=W-x;if(y+h>H)h=H-y;if(w<1||h<1)return;
  fill_color_index(gd,c);interior_style(gd,INT_SOLID,FALSE);dcrectangle(gd,x,y,x+w-1,y+h-1);
}
static void box(x,y,w,h,c) int x,y,w,h,c;{rect(x,y,w,h,black);rect(x+1,y+1,w-2,h-2,c);}
static void text(x,y,s,fg,bg) int x,y,fg,bg;char *s;{
  int n=strlen(s);if(x<0||y<0||y+16>H)return;if(n>(W-x)/8)n=(W-x)/8;if(n<1)return;
  fm_colors(gd,fg,bg);fm_write(gd,x,y,s,n,FALSE,TRUE);
}
static void button(x,y,w,s,on) int x,y,w,on;char *s;{
  int b=on?white:chrome;box(x,y,w,24,b);text(x+(w-8*strlen(s))/2,y+4,s,black,b);
}
static int outcode(x,y) int x,y;{return (x<CX?1:x>vc?2:0)|(y<CY?4:y>vr?8:0);}
static void seg(x,y,X,Y,c) int x,y,X,Y,c;{
 int a,b,o,xx,yy;
 if(clipping)while(1){a=outcode(x,y);b=outcode(X,Y);if(!(a|b))break;if(a&b)return;o=a?a:b;
 if(o&4){yy=CY;xx=x+(long)(X-x)*(CY-y)/(Y-y);}
 else if(o&8){yy=vr;xx=x+(long)(X-x)*(vr-y)/(Y-y);}
 else if(o&1){xx=CX;yy=y+(long)(Y-y)*(CX-x)/(X-x);}
 else {xx=vc;yy=y+(long)(Y-y)*(vc-x)/(X-x);}
 if(o==a){x=xx;y=yy;}else {X=xx;Y=yy;}}
 line_color_index(gd,c);dcmove(gd,x,y);dcdraw(gd,X,Y);}
static void outline(x,y,X,Y,c) int x,y,X,Y,c;{seg(x,y,X,y,c);seg(X,y,X,Y,c);seg(X,Y,x,Y,c);seg(x,Y,x,y,c);}
static int rubber;
static void render(p) Obj *p;{
  int x,y,X,Y,c,i,j,k,n,a,b,ys,xx,ints[SAMPLES],vx[SAMPLES],vy[SAMPLES],v[130];double cx,cy,rx,ry,t;
  x=sx(mn(p->x,p->X));X=sx(mx(p->x,p->X));y=sy(mn(p->y,p->Y));Y=sy(mx(p->y,p->Y));c=cc[p->col];
  if(p->type==LINE){seg(sx(p->x),sy(p->y),sx(p->X),sy(p->Y),c);return;}
  if(p->type==PATH||p->type==SPLINE){
    if(p->type==SPLINE){n=curve(p);for(i=0;i<n;i++){vx[i]=sx(cvx[i]);vy[i]=sy(cvy[i]);}}else{n=p->np;for(i=0;i<n;i++){vx[i]=sx(pathx(p,i));vy[i]=sy(pathy(p,i));}}
    if(p->fill&&!rubber&&p->closed){for(ys=mx(y,CY);ys<=mn(Y,vr);ys++){k=0;for(i=0;i<n;i++){j=(i+1)%n;a=vy[i];b=vy[j];if((a<=ys&&b>ys)||(b<=ys&&a>ys)){xx=vx[i]+(long)(ys-a)*(vx[j]-vx[i])/(b-a);for(j=k;j>0&&ints[j-1]>xx;j--)ints[j]=ints[j-1];ints[j]=xx;k++;}}for(i=0;i+1<k;i+=2)seg(ints[i],ys,ints[i+1],ys,c);}}
    else {for(i=1;i<n;i++)seg(vx[i-1],vy[i-1],vx[i],vy[i],c);if(p->closed)seg(vx[n-1],vy[n-1],vx[0],vy[0],c);}return;}
  if(p->type==TEXT&&rubber){outline(x,y,X,Y,c);return;}
  if(p->type==TEXT){int ch,row,col,dx,dy,a,b,k,fw,fh;W9Font *f=w9font(p->size,0);fw=f?f->w:8;fh=f?f->h:14;
    for(k=0;p->text[k]&&p->x+k*fw+fw<=PW;k++){
      ch=(unsigned char)p->text[k];if(ch<32||ch>126)ch='?';
      for(row=0;row<fh;row++)for(col=0;col<fw;col++)if(f?w9fbit(f,ch,col,row):(glyphs[ch-32][row]&(1<<col))){
        dx=p->x+k*fw+col;dy=p->y+row;a=sx(dx);b=sy(dy);
        rect(a,b,mx(1,sx(dx+1)-a),mx(1,sy(dy+1)-b),c);
      }
    }return;}
  if(p->type==BOX){if(p->fill&&!rubber)rect(x,y,X-x+1,Y-y+1,c);else outline(x,y,X,Y,c);return;}
  cx=(x+X)/2.0;cy=(y+Y)/2.0;rx=(X-x)/2.0;ry=(Y-y)/2.0;
  for(i=0;i<=64;i++){t=6.283185307*i/64;v[2*i]=(int)(cx+rx*cos(t)+0.5);v[2*i+1]=(int)(cy+ry*sin(t)+0.5);}
  if(p->fill&&!rubber){if(ry<0.5){seg(x,y,X,y,c);}else for(i=mx(y,CY);i<=mn(Y,vr);i++){t=(i-cy)/ry;xx=(int)(rx*sqrt(1.0-t*t>0?1.0-t*t:0.0)+0.5);seg((int)(cx-xx+0.5),i,(int)(cx+xx+0.5),i,c);}}
  else {for(i=1;i<=64;i++)seg(v[2*i-2],v[2*i-1],v[2*i],v[2*i+1],c);}
}
static void xorobj(p) Obj *p;{
  clipping=1;rubber=1;drawing_mode(gd,10);render(p);drawing_mode(gd,3);rubber=0;clipping=0;
}
static void handles(p) Obj *p;{
  int x,y,X,Y,i;x=sx(mn(p->x,p->X));X=sx(mx(p->x,p->X));y=sy(mn(p->y,p->Y));Y=sy(mx(p->y,p->Y));
  if(p->type==TEXT){X=sx(mn(PW-1,p->x+strlen(p->text)*w9fw[p->size]));Y=sy(mn(PH-1,p->y+w9fh[p->size]-1));}
  outline(x,y,X,Y,gray);if(p->type==TEXT)return;if(p->type==SPLINE){for(i=0;i<p->np;i++)rect(sx(pathx(p,i))-3,sy(pathy(p,i))-3,7,7,black);return;}rect(x-2,y-2,5,5,black);rect(X-2,Y-2,5,5,black);rect(X-2,y-2,5,5,black);rect(x-2,Y-2,5,5,black);
}
static void splinepoints(p,n,x,y) Obj *p;int n,*x,*y;{
 int i;p->type=SPLINE;p->np=n;p->x=p->X=x[0];p->y=p->Y=y[0];
 for(i=1;i<n;i++){p->x=mn(p->x,x[i]);p->X=mx(p->X,x[i]);p->y=mn(p->y,y[i]);p->Y=mx(p->Y,y[i]);}
 for(i=0;i<n;i++){p->px[i]=(long)(x[i]-p->x)*1000/mx(1,p->X-p->x);p->py[i]=(long)(y[i]-p->y)*1000/mx(1,p->Y-p->y);}
}
static void moveknot(p,q,k,x,y) Obj *p,*q;int k,x,y;{
 int i,dx,dy;int x1[NPTS],y1[NPTS],lx1[NPTS],ly1[NPTS],rx1[NPTS],ry1[NPTS];
 *q=*p;dx=x-pathx(p,k);dy=y-pathy(p,k);
 for(i=0;i<p->np;i++){x1[i]=pathx(p,i);y1[i]=pathy(p,i);lx1[i]=(int)scalex(p,p->lx[i]);ly1[i]=(int)scaley(p,p->ly[i]);rx1[i]=(int)scalex(p,p->rx[i]);ry1[i]=(int)scaley(p,p->ry[i]);}
 x1[k]=x;y1[k]=y;
 splinepoints(q,p->np,x1,y1);
 if(p->smode==2){
 lx1[k]=bound(lx1[k]+dx,0,PW-1);ly1[k]=bound(ly1[k]+dy,0,PH-1);rx1[k]=bound(rx1[k]+dx,0,PW-1);ry1[k]=bound(ry1[k]+dy,0,PH-1);
 for(i=0;i<p->np;i++){q->x=mn(q->x,mn(lx1[i],rx1[i]));q->X=mx(q->X,mx(lx1[i],rx1[i]));q->y=mn(q->y,mn(ly1[i],ry1[i]));q->Y=mx(q->Y,mx(ly1[i],ry1[i]));}
 for(i=0;i<p->np;i++){
 q->px[i]=(long)(x1[i]-q->x)*1000/mx(1,q->X-q->x);q->py[i]=(long)(y1[i]-q->y)*1000/mx(1,q->Y-q->y);
 q->lx[i]=(long)(lx1[i]-q->x)*1000/mx(1,q->X-q->x);q->ly[i]=(long)(ly1[i]-q->y)*1000/mx(1,q->Y-q->y);
 q->rx[i]=(long)(rx1[i]-q->x)*1000/mx(1,q->X-q->x);q->ry[i]=(long)(ry1[i]-q->y)*1000/mx(1,q->Y-q->y);}
 }
}
static void finishspline(closed) int closed;{
 if(knots<2||(closed&&knots<3)){say("Need more spline knots");return;}
 memset((char *)&preview,0,sizeof(preview));splinepoints(&preview,knots,kx,ky);preview.closed=closed;preview.fill=closed&&filled;preview.col=ink;preview.size=W9F_DEFAULT;
 if(add(&preview)){knots=creating=0;tool=0;say("Spline added. Select and drag its knots.");}
}
static void draw(){
  int i,x,y;char b[200];band=0;rect(0,0,W,H,chrome);
  if(W<600||H<440){text(8,8,"Enlarge window to restore drawing page",black,chrome);make_picture_current(gd);dirty=0;return;}
  layout();for(i=0;i<8;i++)button(4+i*72,5,68,bar[i],0);
  
  for(i=0;i<5;i++)button(7,43+i*28,106,tools[i],tool==i);
  button(7,183,48,"Text",tool==TEXT);button(57,183,56,"Spline",tool==SPLINE);
  button(7,215,106,filled?"Fill: on":"Fill: off",filled);
  text(8,246,"Colour",black,chrome);
  for(i=0;i<12;i++){x=8+(i%3)*34;y=266+(i/3)*28;
    box(x,y,30,24,cc[i]);if(i==ink){outline(x+2,y+2,x+27,y+21,black);outline(x+3,y+3,x+26,y+20,white);}}
  button(7,383,32,"-",0);button(42,383,32,"+",0);button(77,383,36,"Fit",fit);
  sprintf(b,"%d%%",zoom);text(8,410,b,black,chrome);sprintf(b,"- %dx%d +",w9fw[textsize],w9fh[textsize]);text(8,427,b,black,chrome);
  rect(CX,CY,vw,vh,gray);clipping=1;
  rect(ox,oy,PW*zoom/100,PH*zoom/100,white);
  for(i=0;i<count;i++){if(!(drag&&tool==0&&i==chosen))render(&ob[i]);}
  if(creating&&knots){if(knots>1){memset((char *)&preview,0,sizeof(preview));splinepoints(&preview,knots,kx,ky);preview.col=ink;render(&preview);}for(i=0;i<knots;i++)rect(sx(kx[i])-2,sy(ky[i])-2,5,5,black);}
  if(chosen>=0&&chosen<count&&!drag&&!creating)handles(&ob[chosen]);
  clipping=0;
  box(CX,H-46,vw,16,chrome);box(W-20,CY,16,vh,chrome);
  if(PW*zoom/100>vw)rect(CX+(long)panx*vw/(PW*zoom/100),H-44,mx(4,(long)vw*vw/(PW*zoom/100)),12,black);
  if(PH*zoom/100>vh)rect(W-18,CY+(long)pany*vh/(PH*zoom/100),12,mx(4,(long)vh*vh/(PH*zoom/100)),black);

  if(mode==MNEW||mode==MQUIT){box(4,H-26,W-8,24,white);text(8,H-22,"Discard unsaved edits?",black,white);button(W-124,H-26,55,"OK",0);button(W-65,H-26,61,"Cancel",0);}
  else if((mode==MOPEN||mode==MSAVE||mode==MEPS)&&!again){wf_draw(&selector,gd,W,H,black,white,chrome);}
  else if(mode){box(4,H-26,W-8,24,white);
    sprintf(b,"%s %.65s_",again?(mode==MOPEN?"Discard changes?":"Overwrite?"):mode==MTEXT?"Text:":mode==MOPEN?"Open/FIG:":mode==MSAVE?"Save:":"EPS:",entry);text(8,H-22,b,black,white);button(W-124,H-26,55,"OK",0);button(W-65,H-26,61,"Cancel",0);}
  else {text(8,H-22,status,black,chrome);sprintf(b,"%d objects%s",count,changed?" *":"");text(W-120,H-22,b,black,chrome);}
  make_picture_current(gd);dirty=0;
}
static int hit(x,y) int x,y;{
  int i,l,t,r,b;Obj *p;
  for(i=count-1;i>=0;i--){p=&ob[i];l=mn(p->x,p->X);r=mx(p->x,p->X);t=mn(p->y,p->Y);b=mx(p->y,p->Y);
    if(p->type==TEXT){r=l+strlen(p->text)*w9fw[p->size];b=t+w9fh[p->size]-1;}
    if(x>=l-4&&x<=r+4&&y>=t-4&&y<=b+4)return i;}
  return -1;
}
static void beginmode(m) int m;{
  mode=m;again=0;if(m==MTEXT)entry[0]=0;
 else if(m==MOPEN||m==MSAVE||m==MEPS)wf_start(&selector,m!=MOPEN,m==MEPS?"drawing.eps":filename,"*",sizeof(entry));
 dirty=1;
}
static void endmode(){
  int i;
  if(mode==MNEW){snapshot();count=0;chosen= -1;changed=0;strcpy(filename,"drawing.w9d");mode=0;say("New drawing");return;}
  if(mode==MQUIT){alive=0;return;}
  if(mode==MTEXT){if(*entry){strncpy(preview.text,entry,64);preview.text[64]=0;preview.X=mn(PW-1,preview.x+w9fw[preview.size]*strlen(preview.text));preview.Y=mn(PH-1,preview.y+w9fh[preview.size]-1);if(add(&preview))say("Text added");}mode=0;return;}
  if(!*entry){mode=0;say("No filename");return;}
  if((mode==MSAVE||mode==MEPS)&&access(entry,0)==0&&!again){again=1;wsetlabel(gd,"W9 Draw - Enter/OK again to overwrite");dirty=1;return;}
  if(mode==MOPEN&&changed&&!again){again=1;wsetlabel(gd,"W9 Draw - Enter/OK again to discard edits");dirty=1;return;}
  if(mode==MSAVE){i=savefile(entry);if(i){strcpy(filename,entry);changed=0;say("Drawing saved");}else say("Save failed");}
  else if(mode==MOPEN){i=openfile(entry);if(i==2){strcpy(filename,"drawing.w9d");say("FIG imported; simplified colours/styles. Save as W9D.");}else if(i){strcpy(filename,entry);say("Drawing loaded");}else say("Unsupported or invalid drawing/FIG file");}
  else {if(exporteps(entry))say("EPS exported");else say("Export failed");}
  mode=0;again=0;wsetlabel(gd,"W9 Draw");dirty=1;
}
static void cancelmode(){mode=0;again=0;wsetlabel(gd,"W9 Draw");say("Cancelled");}
static void selectresult(r) int r;{
 if(r<0)cancelmode();else if(r>0){strcpy(entry,selector.path);endmode();}dirty=1;
}
static void key(c,k) int c,k;{
  int n;if(c&K_UP)return;
  if(c&K_SPECIAL){if(!mode&&(k==K_LEFT_ARROW||k==K_RIGHT_ARROW||k==K_UP_ARROW||k==K_DOWN_ARROW)){
 if(!fit){if(k==K_LEFT_ARROW)panx-=32;if(k==K_RIGHT_ARROW)panx+=32;if(k==K_UP_ARROW)pany-=32;if(k==K_DOWN_ARROW)pany+=32;layout();dirty=1;}return;}
 if(k==K_ENTER||k==K_RETURN||k==K_NP_ENTER)k=13;else if(k==K_BACKSPACE||k==K_DELETE_CHAR)k=8;else if(k==K_TAB)k=9;else if(k==K_STOP)k=27;else return;c &= ~K_CONTROL_B;}
  if(c&K_CONTROL_B&&k>=64&&k<128)k&=31;
  if((mode==MOPEN||mode==MSAVE||mode==MEPS)&&!again){selectresult(wf_key(&selector,k));return;}
  if(mode){n=strlen(entry);if(k==27){cancelmode();return;}
    if(k==13||k==10){endmode();return;}if(again)return;if(mode==MNEW||mode==MQUIT)return;if(k==8||k==127){if(n)entry[n-1]=0;again=0;}
    else if(k==21){entry[0]=0;again=0;}
    else if(k>=32&&k<127&&n<(mode==MTEXT?64:190)){entry[n]=k;entry[n+1]=0;again=0;}
    dirty=1;return;}
  if(creating){if(k==13||k==10)finishspline(0);else if(k=='c'||k=='C')finishspline(1);else if(k==27){creating=knots=0;say("Spline cancelled");}else if(k==8||k==127){if(knots)knots--;dirty=1;}return;}
  if(k==17){if(changed){mode=MQUIT;dirty=1;}else alive=0;return;}if(k==26||k=='u')undo();else if(k==127||k==8)del();
  else if(k=='s'||k==19)beginmode(MSAVE);else if(k=='o')beginmode(MOPEN);else if(k=='+'||k=='=')changezoom(zoom*5/4+1);else if(k=='-')changezoom(zoom*4/5);else if(k=='['||k==']'){textsize=bound(textsize+(k==']'?1:-1),0,W9FS-1);if(chosen>=0&&ob[chosen].type==TEXT){snapshot();ob[chosen].size=textsize;ob[chosen].X=mn(PW-1,ob[chosen].x+w9fw[textsize]*strlen(ob[chosen].text));ob[chosen].Y=mn(PH-1,ob[chosen].y+w9fh[textsize]-1);changed=1;}dirty=1;}else if(k=='1')changezoom(100);else if(k=='f'||k=='F'){fit=1;panx=pany=0;dirty=1;}
}
static void click(x,y) int x,y;{
  int i,l,t,r,b;Obj *p;if(W<600||H<440)return;if((mode==MOPEN||mode==MSAVE||mode==MEPS)&&!again){selectresult(wf_click(&selector,x,y));return;}if(mode){if(y>=H-26&&y<H-2){if(x>=W-65)cancelmode();else if(x>=W-124)endmode();}return;}
  if(y>=5&&y<29&&x>=4&&x<580){i=(x-4)/72;
    switch(i){case 0:if(changed){mode=MNEW;dirty=1;}else{snapshot();count=0;chosen= -1;strcpy(filename,"drawing.w9d");say("New drawing");}break;
    case 1:beginmode(MOPEN);break;case 2:beginmode(MSAVE);break;case 3:beginmode(MEPS);break;
    case 4:undo();break;case 5:del();break;case 6:duplicate();break;case 7:if(changed){mode=MQUIT;dirty=1;}else alive=0;break;}return;}
  if(x>=7&&x<113&&y>=43&&y<211){i=(y-43)/28;creating=knots=0;if(i<5)tool=i;else tool=x<57?TEXT:SPLINE;if(tool==SPLINE)say("Click knots, Enter open, C closed, Esc cancel");dirty=1;return;}
  if(x>=7&&x<113&&y>=215&&y<239){filled=!filled;if(tool==0&&chosen>=0&&ob[chosen].type!=TEXT&&ob[chosen].type!=LINE){snapshot();ob[chosen].fill=filled;changed=1;}dirty=1;return;}
  if(x>=8&&x<110&&y>=266&&y<378){i=(y-266)/28*3+(x-8)/34;if(i<12){ink=i;dirty=1;}return;}
  if(x>=7&&x<113&&y>=427&&y<444){key(0,x<60?'[':']');return;}
  if(y>=383&&y<407&&x>=7&&x<113){if(x<40)changezoom(zoom*4/5);else if(x<75)changezoom(zoom*5/4+1);else{fit=1;panx=pany=0;dirty=1;}return;}
  if(y>=H-46&&y<H-30&&x>=CX&&x<=vc){panx=(long)(x-CX)*mx(0,PW*zoom/100-vw)/mx(1,vw-1);layout();dirty=1;return;}
  if(x>=W-20&&x<W-4&&y>=CY&&y<=vr){pany=(long)(y-CY)*mx(0,PH*zoom/100-vh)/mx(1,vh-1);layout();dirty=1;return;}
  if(x<CX||x>vc||y<CY||y>vr||x<ox||x>=sx(PW)||y<oy||y>=sy(PH))return;
  ax=bound(ux(x),0,PW-1);ay=bound(uy(y),0,PH-1);
  if(tool==SPLINE){if(knots<NPTS){kx[knots]=ax;ky[knots++]=ay;creating=1;chosen= -1;say("Click knots; Enter open / C closed / Esc cancel");}return;}
  if(tool==0){handle=0;
    if(chosen>=0&&chosen<count){p=&ob[chosen];l=mn(p->x,p->X);r=mx(p->x,p->X);t=mn(p->y,p->Y);b=mx(p->y,p->Y);
      if(p->type==SPLINE){for(i=0;i<p->np;i++)if(abs(ax-pathx(p,i))<=mx(1,500/zoom)&&abs(ay-pathy(p,i))<=mx(1,500/zoom)){handle=100+i;break;}}
      else if(p->type!=TEXT){if(abs(ax-l)<=mx(1,500/zoom)&&abs(ay-t)<=mx(1,500/zoom))handle=1;else if(abs(ax-r)<=mx(1,500/zoom)&&abs(ay-t)<=mx(1,500/zoom))handle=2;else if(abs(ax-l)<=mx(1,500/zoom)&&abs(ay-b)<=mx(1,500/zoom))handle=3;else if(abs(ax-r)<=mx(1,500/zoom)&&abs(ay-b)<=mx(1,500/zoom))handle=4;}
    }
    if(!handle){if(chosen>=0&&chosen<count){p=&ob[chosen];if(ax<mn(p->x,p->X)-4||ax>mx(p->x,p->X)+4||ay<mn(p->y,p->Y)-4||ay>mx(p->y,p->Y)+4)chosen=hit(ax,ay);}else chosen=hit(ax,ay);}
    if(chosen>=0){preview=ob[chosen];filled=preview.fill;drag=1;}dirty=1;return;}
  memset((char *)&preview,0,sizeof(preview));preview.type=tool;preview.size=textsize;preview.x=preview.X=ax;preview.y=preview.Y=ay;preview.col=ink;preview.fill=filled;chosen= -1;
  if(tool==TEXT){preview.y=mn(preview.y,PH-w9fh[preview.size]);beginmode(MTEXT);return;}drag=1;dirty=1;
}
static void motion(x,y,end) int x,y,end;{
  int dx,dy,r;Obj *p;x=bound(ux(x),0,PW-1);y=bound(uy(y),0,PH-1);
  if(tool==0&&chosen>=0){p=&ob[chosen];dx=bound(x-ax,-mn(p->x,p->X),PW-1-mx(p->x,p->X));dy=bound(y-ay,-mn(p->y,p->Y),PH-1-mx(p->y,p->Y));
    preview=*p;
    if(handle>=100){moveknot(p,&preview,handle-100,x,y);}
    else if(handle){int l,t,r,b,nx,ny,ox,oy; l=mn(p->x,p->X);r=mx(p->x,p->X);t=mn(p->y,p->Y);b=mx(p->y,p->Y);
      ox=(handle==1||handle==3)?r:l;oy=(handle==1||handle==2)?b:t;
      nx=bound(x,0,PW-1);ny=bound(y,0,PH-1);
      if(p->type==CIRC){int d;d=mn(abs(nx-ox),abs(ny-oy));nx=ox+(nx<ox?-d:d);ny=oy+(ny<oy?-d:d);}
      if(p->x<=p->X){preview.x=mn(ox,nx);preview.X=mx(ox,nx);}else{preview.x=mx(ox,nx);preview.X=mn(ox,nx);}
      if(p->y<=p->Y){preview.y=mn(oy,ny);preview.Y=mx(oy,ny);}else{preview.y=mx(oy,ny);preview.Y=mn(oy,ny);}
    }else{preview.x+=dx;preview.X+=dx;preview.y+=dy;preview.Y+=dy;}
    if(end&&memcmp((char *)&preview,(char *)p,sizeof(Obj))){snapshot();*p=preview;changed=1;}}
  else {
    if(tool==CIRC){dx=x-ax;dy=y-ay;r=mn(abs(dx),abs(dy));if(!r)r=mx(abs(dx),abs(dy));
      x=bound(ax+(dx<0?-r:r),0,PW-1);y=bound(ay+(dy<0?-r:r),0,PH-1);
      r=mn(abs(x-ax),abs(y-ay));x=ax+(dx<0?-r:r);y=ay+(dy<0?-r:r);}
    preview.X=x;preview.Y=y;
    if(end&&(x!=ax||y!=ay)){if(add(&preview))say("Object added; use Select to move");}
  }
  if(end){drag=0;dirty=1;}
}
static void packet(p) struct event_code *p;{
  int c=p->control_byte,k=p->data_byte,x,y,w,h,px,py,rw,rh;
  if(c&K_EVENT){switch(p->event_byte){
    case K_DESTROY:alive=0;return;case K_REPAINT:case K_ICON_EXP:dirty=1;return;
    case K_SIZE_LR_CT:if(!wgetcoords(gd,&x,&y,&w,&h,&px,&py,&rw,&rh)&&w>0&&h>0){W=w;H=h;layout();drag=0;winput_conf(wd,K_TRACK,0);dirty=1;}return;
    case K_MOUSE_MOVE:if(drag)motion(p->x,p->y,0);return;
    case K_USELECTED:case K_OVERFLOW:drag=0;winput_conf(wd,K_TRACK,0);dirty=1;return;
    case K_BUTTON:break;default:return;}}
  if(k==K_BUTTON1&&(c&(K_EVENT|K_SPECIAL))){
    if(c&K_UP){if(drag)motion(p->x,p->y,1);winput_conf(wd,K_TRACK,0);}
    else {wtop(gd,TRUE);wselect(gd,TRUE);click(p->x,p->y);if(drag)winput_conf(wd,K_TRACK,1);}}
  else if(!(c&K_EVENT)){if(drag){drag=0;winput_conf(wd,K_TRACK,0);}key(c,k);}
}
static int openwin(){
  char wn[128],n[40],p[128],driver[40];int wx,wy,ix,iy,sw,sh,depth,sfkh,flags;
  if(!getenv("WMDIR"))return -1;wmpathmake("WMDIR","wm",wn);
  if((wmfd=open(wn,O_RDWR))<0||winit(wmfd))return -1;
  wdfltpos(wmfd,5,&wx,&wy,&ix,&iy,n);wmpathmake("WMDIR",n,p);wgetscreen(wmfd,&sw,&sh,&depth,&colors,&sfkh);
  RW=sw-32;RH=sh-64;W=mn(W,RW);H=mn(H,RH);
  if(W<600||H<440)return -1;
  if(wcreate_graphics(wmfd,p,(sw-W)/2,(sh-H)/2,W,H,RW,RH,FALSE,TRUE))return -1;
  wminquire(wmfd,"WMDRIVER",driver);if((gd=gopen(p,OUTDEV,driver,0))<0||winit(gd))return -1;
  wautodestroy(gd,1);wrecover(gd,1);mapping_mode(gd,TRUE);clip_indicator(gd,CLIP_TO_RECT);
  if(colors<2)colors=2;if(colors>256)colors=256;palette();
  if(fm_load(gd,"/usr/lib/raster/8x16/lp.8U",&font)<0)return -1;wsetecho(gd,3,0,0,FALSE);
  if((wd=open(p,O_RDWR|O_NDELAY))<0||winit(wd)||wgskbd(wd,2)<0)return -1;
  flags=fcntl(wd,F_GETFL,0);if(flags<0||fcntl(wd,F_SETFL,flags|O_NDELAY)<0)return -1;
  wscroll_set(gd,SCROLLBAR_H|SCROLLBAR_V,SCROLLBAR_USERMODE);wsetlabel(gd,"W9 Draw");wtop(gd,TRUE);wselect(gd,TRUE);return 0;
}
static void closewin(){if(wd>=0)close(wd);if(gd>=0){if(font>=0)fm_remove(gd,font);wterminate(gd);gclose(gd);}if(wmfd>=0)close(wmfd);}
static int test(){
  Obj p;char a[80],b[80];int ok;
  sprintf(a,"/tmp/w9draw.%d",getpid());sprintf(b,"/tmp/w9eps.%d",getpid());
  memset((char *)&p,0,sizeof(p));p.type=BOX;p.x=10;p.y=20;p.X=100;p.Y=120;p.col=3;p.fill=1;add(&p);
  p.type=TEXT;p.size=W9F_DEFAULT;strcpy(p.text,"(hello)");p.x=40;p.y=60;p.X=100;p.Y=76;add(&p);
  ok=count==2&&savefile(a)&&exporteps(b);count=0;ok=ok&&readfile(a)&&count==2&&!strcmp(ob[1].text,"(hello)")&&ob[0].fill;
  chosen=0;tool=0;ax=100;ay=120;handle=4;drag=1;motion(CX+150,CY+160,1);ok=ok&&ob[0].x==10&&ob[0].y==20&&ob[0].X==150&&ob[0].Y==160;
  ax=50;ay=50;handle=0;drag=1;motion(CX+60,CY+60,1);ok=ok&&ob[0].x==20&&ob[0].y==30&&ob[0].X==160&&ob[0].Y==170;
  fit=0;zoom=200;W=780;H=472;panx=100;pany=80;layout();
  ok=ok&&ux(sx(120))==120&&uy(sy(90))==90;
  ax=50;ay=50;drag=1;motion(sx(60),sy(60),1);
  ok=ok&&ob[0].x==30&&ob[0].y==40&&ob[0].X==170&&ob[0].Y==180;
  fit=1;W=640;H=450;layout();ok=ok&&sx(PW)<=vc+1&&sy(PH)<=vr+1&&panx==0&&pany==0;
  unlink(a);unlink(b);printf("W9 Draw storage, EPS, resize, move, zoom: %s\n",ok?"PASS":"FAIL");return ok?0:1;
}
static int testspline(){
 Obj a,b;int x[3],y[3],n,ok;char file[80];
 x[0]=20;x[1]=100;x[2]=180;y[0]=80;y[1]=20;y[2]=80;
 memset((char *)&a,0,sizeof(a));splinepoints(&a,3,x,y);a.size=W9F_DEFAULT;
 n=curve(&a);ok=n==17&&cvx[0]==20&&cvy[8]==20&&cvx[n-1]==180;
 moveknot(&a,&b,1,110,40);ok=ok&&abs(pathx(&b,1)-110)<=1&&abs(pathy(&b,1)-40)<=1;
 sprintf(file,"/tmp/w9s%ld",(long)getpid());count=0;add(&b);ok=ok&&savefile(file);count=0;ok=ok&&readfile(file)&&count==1&&ob[0].type==SPLINE&&ob[0].np==3;unlink(file);
 puts(ok?"W9 Draw spline knots, curve, edit, storage PASS":"W9 Draw spline test FAIL");return ok?0:1;
}
int main(argc,argv) int argc;char **argv;{
  struct event_code e[25];int n,i;
  if(argc==2&&!strcmp(argv[1],"-test-spline"))return testspline();
  if(argc==3&&!strcmp(argv[1],"-test-fig")){int i,n=0;if(!figread(argv[2]))return 1;for(i=0;i<count;i++)if(ob[i].type==SPLINE)n++;printf("FIG %d objects, %d retained splines\n",count,n);return 0;}
  if(argc==2&&!strcmp(argv[1],"-test"))return test();
  if(argc==3&&!strcmp(argv[1],"-figtest")){if(!figread(argv[2])){fprintf(stderr,"FIG import failed: %s\n",argv[2]);return 1;}printf("FIG: %d objects, %d warnings\n",count,figwarn);return 0;}
  if(argc>2||(argc==2&&strlen(argv[1])>=sizeof(filename))){fprintf(stderr,"usage: w9draw [drawing.w9d]\n");return 1;}
  if(argc==2){i=openfile(argv[1]);if(!i){fprintf(stderr,"Cannot read drawing/FIG\n");return 1;}if(i==1)strcpy(filename,argv[1]);else say("FIG imported; simplified colours/styles. Save as W9D.");hasundo=0;}
  signal(SIGINT,stop);signal(SIGTERM,stop);signal(SIGHUP,stop);
  if(openwin()<0){perror("W9 Draw");closewin();return 1;}
  draw();while(alive){n=winput_read(wd,e,25);for(i=0;i<n&&alive;i++)packet(&e[i]);if(alive&&dirty)draw();if(alive&&drag&&(!band||memcmp((char *)&shown,(char *)&preview,sizeof(Obj)))){if(band)xorobj(&shown);shown=preview;xorobj(&shown);band=1;make_picture_current(gd);}if(alive)w9wait(wd,W9_IDLE,n);}
  closewin();return 0;
}
