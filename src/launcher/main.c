#include "w9version.h"
/* W9 Desktop Launcher - native HP-UX 7 / Windows/9000. */
#include "w9wait.h"
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <signal.h>
#include <starbase.c.h>
#include <window.h>
#include "w9reg.h"
#define HGT 58
#define CELL 72
#define LEFT 40
#define TOP 48
#define TASK_W 246
#define TASK_RIGHT 64
#define GAP 48
static char *names[]={"Files","Edit","View","Paint","Draw","Clock","Calendar","Calc","Monitor","Web","Tiles","Terminal","Word"};
static char *apps[]={"w9files","w9edit","w9view","w9paint","w9draw","w9clock","w9cal","w9calc","w9mon","w9web","w9tiles","wsh","w9word"};
#define N ((int)(sizeof(names)/sizeof(names[0])))
#define CONTENT (4+N*CELL)
static int W,H,RW,RH,sw,sh,gd= -1,wd= -1,wmfd= -1,font= -1,colors,alive=1,dirty=1;
static int black,white,chrome,blue,green,gold,red,gray;
static int rgb[256][3],offset,sel= -1,sblast= -1,sbpos= -1;
static char bindir[180],status[128];
static void stop(){alive=0;}
static int mn(a,b) int a,b;{return a<b?a:b;}
static int mx(a,b) int a,b;{return a>b?a:b;}
static int limit(w) int w;{return mx(0,CONTENT-w);}
static int startwidth(screen) int screen;{
  return mn(CONTENT,mx(144,screen-LEFT-TASK_W-TASK_RIGHT-GAP));
}
static int clamp(v,w) int v,w;{return mx(0,mn(v,limit(w)));}
static int cellat(x,off,w) int x,off,w;{
  int pos=x+off-2,i;if(x<0||x>=w||pos<0)return -1;
  i=pos/CELL;return i<N?i:-1;
}
static void scrollbar(){
  int last=limit(W),size;
  offset=clamp(offset,W);
  if(last==sblast&&offset==sbpos)return;
  if(last>0){size=mx(1,(long)W*last/CONTENT);
    wscroll_set(gd,SCROLLBAR_H,SCROLLBAR_USERMODE|SCROLLBAR_ARROWS|SCROLLBAR_ELEVATOR|SCROLLBAR_SCALE,offset,0,last,size);
  }else wscroll_set(gd,SCROLLBAR_H,SCROLLBAR_USERMODE,0);
  sblast=last;sbpos=offset;
}
static void scroll(v) int v;{offset=clamp(v,W);dirty=1;scrollbar();}

static int near(v)
unsigned long v;
{
  int i,r,g,b,dr,dg,db,best=0;long d,bd=0x7fffffffL;
  r=(v>>16)&255;g=(v>>8)&255;b=v&255;
  for(i=0;i<colors;i++){
    dr=r-rgb[i][0];dg=g-rgb[i][1];db=b-rgb[i][2];
    d=(long)dr*dr*2+(long)dg*dg*4+(long)db*db;
    if(d<bd){bd=d;best=i;if(!d)break;}
  }return best;
}
static void palette()
{
  float c[256][3];int i,j;
  inquire_color_table(gd,0,colors,c);
  for(i=0;i<colors;i++)for(j=0;j<3;j++)rgb[i][j]=(int)(c[i][j]*255+0.5);
  black=near(0L);white=near(0xffffffL);chrome=near(0xe0e0e0L);
  blue=near(0x286aa9L);green=near(0x388a52L);
  gold=near(0xe5b035L);red=near(0xad3540L);gray=near(0x909090L);
  if(black==white){black=0;white=1;}
  if(chrome==black)chrome=white;
}
static void rect(x,y,w,h,c)
int x,y,w,h,c;
{
  if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}
  if(x+w>W)w=W-x;if(y+h>H)h=H-y;
  if(w<1||h<1)return;
  fill_color_index(gd,c);interior_style(gd,INT_SOLID,FALSE);
  dcrectangle(gd,x,y,x+w-1,y+h-1);
}
static void box(x,y,w,h,c)
int x,y,w,h,c;
{rect(x,y,w,h,black);rect(x+1,y+1,w-2,h-2,c);}
static void text(x,y,s,fg,bg)
int x,y,fg,bg;char *s;
{
  int n=strlen(s),skip;if(y<0||y+16>H)return;
  if(x<0){skip=(-x+7)/8;if(skip>=n)return;s+=skip;n-=skip;x+=skip*8;}
  if(n>(W-x)/8)n=(W-x)/8;if(n<1)return;
  fm_colors(gd,fg,bg);fm_write(gd,x,y,s,n,FALSE,TRUE);
}
static void line(x,y,X,Y,c)
int x,y,X,Y,c;
{
  int dx=abs(X-x),dy=abs(Y-y),sx=x<X?1:-1,sy=y<Y?1:-1,e=dx-dy,t;
  for(;;){rect(x,y,1,1,c);if(x==X&&y==Y)break;t=2*e;
    if(t> -dy){e-=dy;x+=sx;}if(t<dx){e+=dx;y+=sy;}}
}
static void circ(x,y,r,c)
int x,y,r,c;
{
  int a=r,b=0,e=1-r;
  while(a>=b){
    rect(x+a,y+b,1,1,c);rect(x-a,y+b,1,1,c);
    rect(x+a,y-b,1,1,c);rect(x-a,y-b,1,1,c);
    rect(x+b,y+a,1,1,c);rect(x-b,y+a,1,1,c);
    rect(x+b,y-a,1,1,c);rect(x-b,y-a,1,1,c);
    b++;if(e<0)e+=2*b+1;else{a--;e+=2*(b-a)+1;}
  }
}
static void icon(i,x,y)
int i,x,y;
{
  int a,b,j;
  if(i==12){box(x+4,y+1,23,29,white);rect(x+7,y+5,17,4,blue);for(j=11;j<26;j+=4)rect(x+7,y+j,17-(j%3)*3,1,black);return;}
  if(i==4){line(x+3,y+27,x+15,y+3,blue);line(x+15,y+3,x+28,y+27,blue);line(x+28,y+27,x+3,y+27,blue);box(x+1,y+25,5,5,white);box(x+13,y+1,5,5,white);box(x+26,y+25,5,5,white);return;}
  if(i>4)i--;
  switch(i){
  case 0: box(x+1,y+7,29,21,gold);box(x+2,y+3,13,9,gold);
    box(x+1,y+11,29,18,gold);line(x+3,y+13,x+27,y+13,white);break;
  case 1: box(x+5,y+1,21,29,white);for(j=8;j<25;j+=5)rect(x+8,y+j,14,1,gray);
    line(x+25,y+3,x+13,y+21,black);line(x+26,y+3,x+14,y+21,gold);break;
  case 2: box(x+1,y+4,29,24,white);rect(x+3,y+6,25,19,blue);
    circ(x+23,y+11,3,gold);line(x+3,y+24,x+11,y+13,white);
    line(x+11,y+13,x+18,y+24,white);line(x+18,y+24,x+24,y+17,green);break;
  case 3: box(x+1,y+8,24,21,white);rect(x+4,y+11,8,6,red);
    rect(x+14,y+11,8,6,blue);rect(x+4,y+19,8,6,gold);rect(x+14,y+19,8,6,green);
    line(x+28,y+1,x+15,y+16,black);line(x+29,y+2,x+16,y+17,gray);break;
  case 4: circ(x+15,y+15,14,black);circ(x+15,y+15,13,white);
    for(j=0;j<4;j++){a=j==1?11:j==3?-11:0;b=j==0?-11:j==2?11:0;rect(x+15+a,y+15+b,2,2,black);}
    line(x+15,y+15,x+15,y+5,black);line(x+15,y+15,x+22,y+18,blue);break;
  case 5: box(x+2,y+4,27,26,white);rect(x+3,y+5,25,7,red);
    rect(x+7,y+1,2,7,black);rect(x+22,y+1,2,7,black);
    for(a=0;a<4;a++)for(b=0;b<3;b++)rect(x+6+a*5,y+15+b*4,3,2,gray);
    rect(x+16,y+19,3,3,blue);break;
  case 6: box(x+5,y+1,22,29,gray);box(x+8,y+4,16,7,white);
    for(a=0;a<3;a++)for(b=0;b<3;b++)rect(x+8+a*5,y+14+b*5,4,4,white);
    rect(x+18,y+24,4,4,blue);break;
  case 7: box(x+1,y+3,29,26,white);rect(x+3,y+5,25,20,black);
    rect(x+6,y+16,4,7,green);rect(x+12,y+10,4,13,green);rect(x+18,y+7,4,16,green);break;
  case 8: circ(x+15,y+15,14,blue);circ(x+15,y+15,13,blue);
    circ(x+15,y+15,8,blue);line(x+1,y+15,x+29,y+15,blue);
    line(x+4,y+8,x+26,y+8,blue);line(x+4,y+22,x+26,y+22,blue);
    line(x+15,y+1,x+15,y+29,blue);break;
  case 9: box(x+1,y+1,29,29,gray);
    for(a=0;a<3;a++)for(b=0;b<3;b++)box(x+3+a*8,y+3+b*8,8,8,
      (a+b)%3==0?gold:(a+b)%3==1?white:blue);break;
  case 10: box(x+1,y+4,29,24,white);rect(x+3,y+6,25,18,black);
    line(x+6,y+10,x+11,y+14,white);line(x+11,y+14,x+6,y+18,white);
    rect(x+14,y+19,7,1,green);break;
  default:box(x+2,y+2,28,28,white);box(x+9,y+9,14,14,blue);break;
  }
}
static void draw()
{
  int i,x,fg,bg;
  rect(0,0,W,H,chrome);offset=clamp(offset,W);
  for(i=0;i<N;i++){
    x=2+i*CELL-offset;if(x+CELL<=0||x>=W)continue;
    bg=i==sel?white:chrome;
    box(x+1,2,CELL-2,HGT-4,bg);
    icon(i,x+(CELL-31)/2,6);
    text(x+(CELL-8*strlen(names[i]))/2,39,names[i],black,bg);
  }
  scrollbar();
  make_picture_current(gd);dirty=0;
}
static void launch(i)
int i;
{
  char p[240];int pid,fd;
  if(i<0||i>=N)return;
  sel=i;dirty=1;
  if(!strcmp(apps[i],"wsh"))strcpy(p,"/usr/bin/wsh");else sprintf(p,"%s/%s",bindir,apps[i]);
  if(access(p,1)!=0){sprintf(status,"%s - %s unavailable",W9_DESKTOP_TITLE,apps[i]);wsetlabel(gd,status);return;}
  pid=fork();
  if(pid==0){
#ifdef SIGCLD
    signal(SIGCLD,SIG_DFL);
#endif
    close(wd);close(wmfd);close(gd);
    fd=open("/dev/null",O_RDONLY);if(fd>=0){dup2(fd,0);if(fd>2)close(fd);}
    if(!strcmp(apps[i],"wsh"))execl(p,p,"-ak",(char *)0);
    else execl(p,p,(char *)0);
    _exit(127);
  }
  if(pid<0)sprintf(status,"%s - could not start %s",W9_DESKTOP_TITLE,names[i]);
  else sprintf(status,"%s - %s",W9_DESKTOP_TITLE,names[i]);
  wsetlabel(gd,status);
}
static int openwin()
{
  char wn[128],n[40],p[128],driver[40];
  int wx,wy,ix,iy,depth,sfkh,flags;
  if(!getenv("WMDIR"))return -1;
  wmpathmake("WMDIR","wm",wn);
  if((wmfd=open(wn,O_RDWR))<0||winit(wmfd))return -1;
  wdfltpos(wmfd,5,&wx,&wy,&ix,&iy,n);wmpathmake("WMDIR",n,p);
  wgetscreen(wmfd,&sw,&sh,&depth,&colors,&sfkh);
  W=startwidth(sw);H=HGT;RW=mn(CONTENT,sw-LEFT-32);RH=HGT;
  if(W>RW)W=RW;
  if(W<144||sh<160)return -1;
  if(wcreate_graphics(wmfd,p,LEFT,TOP,W,H,RW,RH,FALSE,TRUE))return -1;
  wminquire(wmfd,"WMDRIVER",driver);
  if((gd=gopen(p,OUTDEV,driver,0))<0||winit(gd))return -1;
  wautodestroy(gd,1);wrecover(gd,1);mapping_mode(gd,TRUE);clip_indicator(gd,CLIP_TO_RECT);
  if(colors<2)colors=2;if(colors>256)colors=256;palette();
  if(fm_load(gd,"/usr/lib/raster/8x16/lp.8U",&font)<0)return -1;
  wsetlabel(gd,W9_DESKTOP_TITLE);wsetecho(gd,3,0,0,FALSE);
  if((wd=open(p,O_RDWR|O_NDELAY))<0||winit(wd)||wgskbd(wd,2)<0)return -1;
  flags=fcntl(wd,F_GETFL,0);if(flags<0||fcntl(wd,F_SETFL,flags|O_NDELAY)<0)return -1;
  wscroll_set(gd,SCROLLBAR_V,SCROLLBAR_USERMODE,0);scrollbar();
  wtop(gd,TRUE);wselect(gd,TRUE);return 0;
}
static void packet(p)
struct event_code *p;
{
  int c=p->control_byte,k=p->data_byte,i,x,y,w,h,px,py,rw,rh;
  if(c&K_EVENT){
    switch(p->event_byte){
    case K_DESTROY:alive=0;return;
    case K_REPAINT:case K_ICON_EXP:dirty=1;return;
    case K_SIZE_LR_CT:
      if(!wgetcoords(gd,&x,&y,&w,&h,&px,&py,&rw,&rh)&&w>0&&h>0&&w<=RW&&h<=RH){W=w;H=h;offset=clamp(offset,W);scrollbar();dirty=1;}return;
    case K_SB_ARROW:if(p->x)scroll(offset+p->x*CELL);return;
    case K_ELEV_CT:if(p->x==SCROLLBAR_H)scroll(p->y);return;
    case K_BUTTON:break;
    default:return;
    }
  }
  if(k==K_BUTTON1&&(c&(K_EVENT|K_SPECIAL))){
    if(!(c&K_UP)&&p->y>=2&&p->y<mn(H-2,HGT-2)){i=cellat(p->x,offset,W);if(i>=0){wtop(gd,TRUE);wselect(gd,TRUE);launch(i);}}
  }else if(!(c&(K_EVENT|K_UP))&&(c&K_SPECIAL)){
    if(k==K_LEFT_ARROW)scroll(offset-CELL);else if(k==K_RIGHT_ARROW)scroll(offset+CELL);
  }else if(!(c&(K_EVENT|K_UP|K_SPECIAL))){
    if(c&K_CONTROL_B&&k>=64&&k<128)k&=31;
    if(k==17){alive=0;return;}
    if(k>='1'&&k<='9')launch(k-'1');
    if(k=='0')launch(9);
    if(k=='w'||k=='W')launch(N-1);
    if(k=='t'||k=='T')for(i=0;i<N;i++)if(!strcmp(apps[i],"wsh"))launch(i);
  }
}
static int test(){
  int ok=sizeof(names)/sizeof(names[0])==sizeof(apps)/sizeof(apps[0]);
  ok=ok&&startwidth(1280)==mn(CONTENT,1280-LEFT-TASK_W-TASK_RIGHT-GAP)&&LEFT+startwidth(1280)+GAP<=1280-TASK_RIGHT-TASK_W;
  ok=ok&&limit(CONTENT)==0&&limit(200)==CONTENT-200;
  ok=ok&&cellat(2,0,200)==0&&cellat(2,CELL,200)==1;
  ok=ok&&cellat(199,CONTENT-200,200)==-1&&cellat(193,CONTENT-200,200)==N-1;
  ok=ok&&clamp(-10,200)==0&&clamp(9999,200)==CONTENT-200;
  printf("W9 Launcher fixed cells, scroll limits, hit detection, placement: %s\n",ok?"PASS":"FAIL");
  return ok?0:1;
}
int main(argc,argv)
int argc;char **argv;
{
  struct event_code e[25];int n,i;char *b=getenv("W9BIN");
  if(argc==2&&!strcmp(argv[1],"-test"))return test();
  if(!b)b="/usr/w9desktop/bin";
  if(*b!='/'||strlen(b)>=sizeof(bindir)){fprintf(stderr,"Invalid W9BIN\n");return 1;}
  strcpy(bindir,b);
  signal(SIGINT,stop);signal(SIGTERM,stop);signal(SIGHUP,stop);
#ifdef SIGCLD
  signal(SIGCLD,SIG_IGN);
#endif
  if(openwin()<0){perror("W9 Desktop");
    if(wd>=0)close(wd);if(gd>=0){wterminate(gd);gclose(gd);}if(wmfd>=0)close(wmfd);return 1;}
  while(alive){
    n=winput_read(wd,e,25);for(i=0;i<n&&alive;i++)packet(&e[i]);
    if(alive&&dirty)draw();if(alive)w9wait(wd,W9_IDLE,n);
  }
  if(wd>=0)close(wd);if(gd>=0){if(font>=0)fm_remove(gd,font);wterminate(gd);gclose(gd);}if(wmfd>=0)close(wmfd);
  return 0;
}
