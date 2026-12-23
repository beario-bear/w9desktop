/* W9 Tasks: native Windows/9000 window list, HP-UX 7, K&R C.
 * Live inventory comes from HP's wlist -l '*', not process guessing.
 * Control uses the native window device interface; never reads target input.
 */
#include "w9wait.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <ctype.h>
#include <sys/stat.h>
#include <starbase.c.h>
#include <window.h>
#include "w9reg.h"
#define MAXWIN WINMAX
#define ROW 22
#define HEAD 25
#define FOOT 25
#define REFRESH 2
typedef struct {char name[WINNAMEMAX],type[4],state[8],label[65];} Entry;
static Entry list[MAXWIN],fresh[MAXWIN];
static int count,offset,failed,alive=1,dirty=1;
static int W=246,H=224,RW=460,RH,gd=-1,wd=-1,wmfd=-1,font=-1;
static int colors,black,white,chrome,gray;
static char own[WINNAMEMAX]="w9tasks",status[96];
static time_t next;
static int min(a,b) int a,b;{return a<b?a:b;}
static int max(a,b) int a,b;{return a>b?a:b;}
static void stop(){alive=0;}
static int rows(){return max(1,(H-HEAD-FOOT)/ROW);}
static void clamp(){offset=max(0,min(offset,count-rows()));}
static int sbpos=-1,sblast=-1,sbrows=-1;
static void scrollbar(){
 int r=rows(),last=max(0,count-r),size;
 clamp();
 if(sbpos==offset&&sblast==last&&sbrows==r)return;
 if(last>0){size=max(1,(long)r*last/count);
 wscroll_set(gd,SCROLLBAR_V,SCROLLBAR_USERMODE|SCROLLBAR_ARROWS|SCROLLBAR_ELEVATOR|SCROLLBAR_SCALE,offset,0,last,size);}
 else wscroll_set(gd,SCROLLBAR_V,SCROLLBAR_USERMODE,0);
 sbpos=offset;sblast=last;sbrows=r;
}
static void message(s) char *s;{strncpy(status,s,sizeof(status)-1);status[sizeof(status)-1]=0;dirty=1;}
/* Last field in wlist(1) is basename; validate against native limits.
 * Numeric fields are not needed, and term0 can use '?' for pan fields. */
static int parse(s,e) char *s;Entry *e;{
 char type[8],state[16],name[WINNAMEMAX],*p,*q;int i,n;
 memset((char *)e,0,sizeof(*e));
 if(sscanf(s,"%7s %15s",type,state)!=2||strlen(type)!=2||strlen(state)!=5)return 0;
 if(strcmp(type,"t0")&&strcmp(type,"gr")&&strcmp(type,"gi")&&strcmp(type,"st"))return 0;
 p=s;for(i=0;i<14;i++){while(*p&&isspace((unsigned char)*p))p++;while(*p&&!isspace((unsigned char)*p))p++;}
 while(*p&&isspace((unsigned char)*p))p++;
 q=p+strlen(p);while(q>p&&isspace((unsigned char)q[-1]))q--;
 n=q-p;if(n<1||n>=WINNAMEMAX)return 0;
 memcpy(name,p,n);name[n]=0;
 if(strchr(name,'/')||!strcmp(name,".")||!strcmp(name,"..")||!strcmp(name,"wm"))return 0;
 for(i=0;i<n;i++)if((unsigned char)name[i]<32)return 0;
 strcpy(e->name,name);strcpy(e->type,type);strcpy(e->state,state);
 strcpy(e->label,name);return 1;
}
static int cmp(a,b) const void *a,*b;{
 const Entry *ea=(const Entry *)a,*eb=(const Entry *)b;long ia,ib;
 if(!strcmp(ea->name,"wconsole"))return !strcmp(eb->name,"wconsole")?0:-1;
 if(!strcmp(eb->name,"wconsole"))return 1;
 if(!strncmp(ea->name,"window",6)&&!strncmp(eb->name,"window",6)&&isdigit((unsigned char)ea->name[6])&&isdigit((unsigned char)eb->name[6])){ia=atol(ea->name+6);ib=atol(eb->name+6);if(ia!=ib)return ia<ib?-1:1;}
 return strcmp(ea->name,eb->name);
}
/* Optional user-owned registration files (one line PID, one label).
 * The live inventory is authoritative; an absent or stale label is ignored. */
static void label(e) Entry *e;{
 char *h=getenv("HOME"),p[256],line[96];FILE *f;long pid;int i;
 struct stat st,ds;char native[128];
 if(!strcmp(e->name,"wconsole")){strcpy(e->label,"Console");return;}
 if(!strcmp(e->type,"t0")){sprintf(e->label,"Term: %s",e->name);return;}
 if(!h||strlen(h)>180||strlen(e->name)>30)return;
 for(i=0;e->name[i];i++)if(!isalnum((unsigned char)e->name[i])&&e->name[i]!='_'&&e->name[i]!='-'&&e->name[i]!='.')return;
 sprintf(p,"%s/.w9tasks/%s",h,e->name);
 if(lstat(p,&st)<0||!S_ISREG(st.st_mode)||st.st_uid!=getuid())return;
 wmpathmake("WMDIR",e->name,native);
 if(stat(native,&ds)<0)return;
 if((f=fopen(p,"r"))==0)return;
 if(fgets(line,sizeof(line),f)){
  unsigned long ino,dev;int n;
  n=sscanf(line,"%ld %lu %lu",&pid,&ino,&dev);
  if(n==3&&pid>1&&kill((int)pid,0)==0&&ino==(unsigned long)ds.st_ino&&dev==(unsigned long)ds.st_rdev&&fgets(line,sizeof(line),f)){
   line[strcspn(line,"\r\n")]=0;
   for(i=0;line[i];i++)if(!isprint((unsigned char)line[i]))line[i]='?';
   if(*line){strncpy(e->label,line,64);e->label[64]=0;}
  }
 }
 fclose(f);
}
static int inventory(a,err) Entry *a;int *err;{
 FILE *f;char line[256];int n=0,r;Entry e;
 f=popen("/usr/bin/wlist -l '*' 2>/dev/null","r");
 if(!f){*err=1;return 0;}
 while(fgets(line,sizeof(line),f))if(parse(line,&e)&&strcmp(e.name,own)&&n<MAXWIN){label(&e);a[n++]=e;}
 r=pclose(f);*err=r!=0;qsort(a,n,sizeof(Entry),cmp);return n;
}
static void refresh(){
 int n,err;
 memset((char *)fresh,0,sizeof(fresh));n=inventory(fresh,&err);
 if(n!=count||err!=failed||memcmp((char *)fresh,(char *)list,n*sizeof(Entry))){
  memcpy((char *)list,(char *)fresh,n*sizeof(Entry));count=n;failed=err;clamp();dirty=1;
 }
 next=time(0)+REFRESH;
}
static int near(v) int v;{
 float c[256][3];int i,r,g,b,d,bd=0x7fffffff,best=0;
 inquire_color_table(gd,0,colors,c);
 for(i=0;i<colors;i++){r=(int)(c[i][0]*255+.5)-v;g=(int)(c[i][1]*255+.5)-v;b=(int)(c[i][2]*255+.5)-v;
 d=r*r+g*g+b*b;if(d<bd){bd=d;best=i;}}
 return best;
}
static void rect(x,y,w,h,c) int x,y,w,h,c;{
 if(x<0||y<0)return;if(x+w>W)w=W-x;if(y+h>H)h=H-y;
 if(w<1||h<1)return;fill_color_index(gd,c);interior_style(gd,INT_SOLID,FALSE);dcrectangle(gd,x,y,x+w-1,y+h-1);
}
static void text(x,y,w,s,fg,bg) int x,y,w,fg,bg;char *s;{
 int n=min(strlen(s),min(w,W-x)/8);if(n<1||x<0||y<0||y+16>H)return;
 fm_colors(gd,fg,bg);fm_write(gd,x,y,s,n,FALSE,TRUE);
}
static void draw(){
 int i,j,y,bg,fg;char s[96],mark[4];rect(0,0,W,H,chrome);
 if(W<150||H<75){text(4,4,W-8,"Enlarge W9 Tasks",black,chrome);make_picture_current(gd);dirty=0;return;}
 sprintf(s,"%d window%s",count,count==1?"":"s");
 text(5,4,W-10,s,black,chrome);
 rect(0,HEAD-1,W,1,black);
 for(i=0;i<rows();i++){j=offset+i;if(j>=count)break;y=HEAD+i*ROW;
  bg=list[j].state[0]=='k'?black:white;fg=bg==black?white:black;
  rect(3,y,W-6,ROW-2,black);rect(4,y+1,W-8,ROW-4,bg);
  /* I is fourth letter of KDTIA; '-' means normal, i means icon. */
  strcpy(mark,list[j].state[3]=='i'?"+":list[j].state[1]=='c'?"o":"-");
  if(!strcmp(list[j].label,list[j].name)){
   if(!strcmp(list[j].type,"t0"))sprintf(s,"Term: %s",list[j].name);
   else sprintf(s,"%s",list[j].name);
  }else sprintf(s,"%s",list[j].label);
  text(8,y+3,12,mark,fg,bg);text(24,y+3,W-32,s,fg,bg);
 }
 y=H-FOOT;rect(0,y,W,FOOT,chrome);rect(0,y,W,1,black);
 if(*status)text(5,y+4,W-10,status,black,chrome);
 else if(failed)text(5,y+4,W-10,"Some windows inaccessible",black,chrome);
 else if(!count)text(5,y+4,W-10,"No other windows",black,chrome);
 else text(5,y+4,W-10,"Click: toggle",black,chrome);
 make_picture_current(gd);dirty=0;
}
static void operate(e,raise) Entry *e;int raise;{
 int fd,icon,r=0;char path[128];
 /* Recheck selected native name, current state at time of click. No target
  * descriptors are held between operations, no keyboard mode change. */
 wmpathmake("WMDIR",e->name,path);
 fd=open(path,O_RDWR|O_NDELAY);
 if(fd<0){message("Window unavailable");return;}
 if(winit(fd)<0){close(fd);message("Cannot access window");return;}
 icon=wiconic(fd,GETICONIC);
 if(icon<0)r=-1;
 else if(icon||raise||wconceal(fd,GETCONCEAL)==1){
  if(wiconic(fd,SETNOICONIC)<0||wtop(fd,SETTOP)<0||wselect(fd,SETSELECT)<0)r=-1;
 }else if(wiconic(fd,SETICONIC)<0)r=-1;
 wterminate(fd);close(fd);
 if(r<0)message("Window action failed");else message("");
 refresh();dirty=1;
}
static void click(x,y,raise) int x,y,raise;{
 int i;Entry e;
 if(W<150||H<75)return;
 if(y>=H-FOOT)return;
 if(y<HEAD)return;
 i=offset+(y-HEAD)/ROW;
 if(i>=count||i<0)return;
 e=list[i];operate(&e,raise);
}
static int openwin(){
 char p[128],wn[128],driver[128];
 int x,y,sw,sh,d,sf,flags;
 if(!getenv("WMDIR")){fprintf(stderr,"Set WMDIR to your live Windows/9000 session\n");return -1;}
 wmpathmake("WMDIR","wm",wn);wmfd=open(wn,O_RDWR);if(wmfd<0||winit(wmfd)<0)return -1;
 if(wgetscreen(wmfd,&sw,&sh,&d,&colors,&sf)<0)return -1;
 RW=min(RW,sw-64);RH=min(560,sh-64);H=min(H,RH);if(sw<W+40||H<75)return -1;
 /* Leave generous space for the WM border and title bar (client
  * origin rather than outer border). Do not hug physical edges. */
 x=max(24,sw-W-64);y=48;wmpathmake("WMDIR",own,p);
 if(wcreate_graphics(wmfd,p,x,y,W,H,RW,RH,FALSE,TRUE)<0)return -1;
 wminquire(wmfd,"WMDRIVER",driver);gd=gopen(p,OUTDEV,driver,0);if(gd<0||winit(gd)<0)return -1;
 wautodestroy(gd,1);wrecover(gd,1);mapping_mode(gd,TRUE);clip_indicator(gd,CLIP_TO_RECT);
 colors=min(256,max(2,colors));black=near(0);white=near(255);chrome=near(210);gray=near(130);
 if(black==white){black=0;white=1;}if(chrome==black)chrome=white;
 if(fm_load(gd,"/usr/lib/raster/8x16/lp.8U",&font)<0)return -1;
 wsetecho(gd,3,0,0,FALSE);
 wd=open(p,O_RDWR|O_NDELAY);if(wd<0||winit(wd)<0||wgskbd(wd,2)<0)return -1;
 flags=fcntl(wd,F_GETFL,0);if(flags<0||fcntl(wd,F_SETFL,flags|O_NDELAY)<0)return -1;
 wscroll_set(gd,SCROLLBAR_H,SCROLLBAR_USERMODE,0);scrollbar();
 wsetlabel(gd,"W9 Tasks");
 /* New windows may begin concealed. Display once, never raise on refresh. */
 if(wtop(gd,SETTOP)<0)return -1;return 0;
}
static void closewin(){
 if(wd>=0){wterminate(wd);close(wd);}
 if(gd>=0){if(font>=0)fm_remove(gd,font);wterminate(gd);gclose(gd);}
 if(wmfd>=0){wterminate(wmfd);close(wmfd);}
}
static void packet(p) struct event_code *p;{
 int c=p->control_byte,k=p->data_byte,x,y,w,h,px,py,rw,rh;
 if(c&K_EVENT)switch(p->event_byte){
 case K_DESTROY:alive=0;return;
 case K_REPAINT:case K_ICON_EXP:dirty=1;return;
 case K_SIZE_LR_CT:sbpos=-1;if(!wgetcoords(gd,&x,&y,&w,&h,&px,&py,&rw,&rh)&&w>0&&h>0){W=w;H=h;clamp();dirty=1;}return;
 case K_SB_ARROW:if(p->y){offset+=p->y;clamp();dirty=1;}return;
 case K_ELEV_CT:{offset=p->y;clamp();dirty=1;}return;
 case K_BUTTON:break;default:return;}
 if((c&(K_EVENT|K_SPECIAL))&&!(c&K_UP)&&(k==K_BUTTON1||k==K_BUTTON2)){
  click(p->x,p->y,k==K_BUTTON2||(c&K_SHIFT_B));return;}
 if(!(c&K_EVENT)&&!(c&K_UP)){
  if((c&K_SPECIAL)&&k==K_UP_ARROW){offset--;clamp();dirty=1;}
  if((c&K_SPECIAL)&&k==K_DOWN_ARROW){offset++;clamp();dirty=1;}
  if(!(c&K_SPECIAL)&&k=='r'){refresh();dirty=1;}
  if(!(c&K_SPECIAL)&&k=='q')alive=0;
 }
}
static int test(){
 Entry e;int ok=parse("gr -t-i- 10 20 300 200 0 0 300 200 10 10 0 1 window12\n",&e);
 ok=ok&&!strcmp(e.name,"window12")&&e.state[3]=='i';
 ok=ok&&parse("t0 k---- 10 20 80 24 ? ? 80 48 20 20 0 1 wconsole\n",&e)&&!strcmp(e.name,"wconsole");
 ok=ok&&!parse("WT KDTIA LOCX LOCY WIDE HIGH PANX PANY RASW RASH ILCX ILCY FGC BGC WINDOW\n",&e);
 puts(ok?"W9 Tasks: wlist parsing PASS":"W9 Tasks: parsing FAIL");return ok?0:1;
}
int main(argc,argv) int argc;char **argv;{
 struct event_code ev[25];int n,i;
 if(argc==2&&!strcmp(argv[1],"-test"))return test();
 if(argc==2&&!strcmp(argv[1],"-list")){
  refresh();for(i=0;i<count;i++)printf("%s %s %s\n",list[i].name,list[i].state,list[i].label);
  if(failed)fprintf(stderr,"wlist reported errors; run as the graphical session owner\n");return failed?1:0;
 }
 if(argc!=1){fprintf(stderr,"usage: w9tasks [-list|-test]\n");return 1;}
 signal(SIGINT,stop);signal(SIGTERM,stop);signal(SIGHUP,stop);
 if(openwin()<0){perror("W9 Tasks");closewin();return 1;}
 refresh();scrollbar();draw();
 while(alive){
  n=winput_read(wd,ev,25);for(i=0;i<n&&alive;i++)packet(&ev[i]);
  if(!alive)break;
  if(time(0)>=next)refresh();
  if(dirty){scrollbar();draw();}w9wait(wd,w9until(next),n);
 }
 closewin();return 0;
}
