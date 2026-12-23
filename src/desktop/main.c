#include "w9wait.h"
/* Native Windows/9000 desktop tools. */
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/time.h>
#include <time.h>
#include <starbase.c.h>
#include <window.h>
#include <signal.h>
#include <stdlib.h>
#include "w9reg.h"
#define CW 8
#define CH 16
static int W,H,RW,RH,colors,black,white,chrome;
static int gd= -1,wd= -1,wmfd= -1,font= -1,alive=1,redraw_needed=1;
static int rgb[256][3];
static unsigned char valid[32768];
static void stop(){alive=0;}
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
static int min(a,b) int a,b; { return a<b?a:b; }
static int max(a,b) int a,b; { return a>b?a:b; }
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
    if(W<180||H<160) return -1;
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


static int kind,year,month,day,cy,cm,cd;
static char *months[]={"January","February","March","April","May","June","July","August","September","October","November","December"};
static char *week[]={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
static int leap(y) int y; { return y%4==0&&(y%100!=0||y%400==0); }
static int days(y,m) int y,m; { static int d[]={31,28,31,30,31,30,31,31,30,31,30,31}; return d[m]+(m==1&&leap(y)); }
static int first(y,m) int y,m; { long d; int i; d=365L*(y-1)+(y-1)/4-(y-1)/100+(y-1)/400; for(i=0;i<m;i++) d+=days(y,i); return (d+1)%7; }
static void today(){time_t t=time((time_t *)0); struct tm *p=localtime(&t); if(p){cy=p->tm_year+1900;cm=p->tm_mon;cd=p->tm_mday;}}
static void monthmove(n) int n; { int y=year,m=month+n; while(m<0){m+=12;y--;} while(m>=12){m-=12;y++;} if(y>=1&&y<=9999){year=y;month=m;} }
static void calendar(){
    int i,j,x,y,cw=(W-16)/7,ch=(H-82)/6,n,fg,bg; char b[40];
    today(); rect(0,0,W,H,white);
    button(8,8,32,"<");button(W-40,8,32,">");
    sprintf(b,"%s %d",months[month],year); str((W-strlen(b)*CW)/2,12,b,black,white);
    for(i=0;i<7;i++) str(8+i*cw+(cw-24)/2,42,week[i],black,white);
    n=first(year,month);
    for(i=1;i<=days(year,month);i++){
        j=n+i-1;x=8+(j%7)*cw;y=62+(j/7)*ch;
        bg=(year==cy&&month==cm&&i==cd)?near(0x245998L):chrome;
        fg=bg==chrome?black:white; box(x,y,cw-2,ch-2,bg);
        sprintf(b,"%d",i);str(x+(cw-strlen(b)*CW)/2,y+max(1,(ch-CH)/2),b,fg,bg);
    }
    button((W-72)/2,H-25,72,"Today");
}
#include "science.h"
#define NC 6
#define NR 9
static char entry[256]="",answer[64]="0";static int fresh=0,error=0;
static char *keys[]={
 "DEG","C","BS","(",")","=",
 "sin","cos","tan","asin","acos","atan",
 "sinh","cosh","tanh","log","ln","exp",
 "sqrt","x^2","x^y","10^x","1/x","n!",
 "MC","MR","M+","M-","pi","Ans",
 "SD+","Mean","s","sigma","n","SDclr",
 "7","8","9","/","%","EE",
 "4","5","6","*","-","+",
 "1","2","3","0",".","+/-"};
static void result(v) double v;{if(v!=v||v>1e99||v< -1e99){error=1;strcpy(answer,"Math error");}else {scans=v;sprintf(answer,"%.12g",v);error=0;fresh=1;}}
static int current(v) double *v;{if(fresh||!*entry){*v=scans;return !error;}if(!sceval(entry,v)){strcpy(answer,"Math/syntax error");error=1;return 0;}return 1;}
static void append(s) char *s;{if(strlen(entry)+strlen(s)<sizeof(entry)-1)strcat(entry,s);}
static void calcinput(s) char *s;{
 double v;int n=strlen(entry);char b[32],*t=s;
 if(!strcmp(s,"C")){entry[0]=0;strcpy(answer,"0");error=fresh=0;return;}
 if(!strcmp(s,"DEG")){scmode=(scmode+1)%3;return;}
 if(!strcmp(s,"BS")){if(n)entry[n-1]=0;error=fresh=0;return;}
 if(!strcmp(s,"MC")){scmem=0;return;}
 if(!strcmp(s,"SDclr")){scn=0;scsum=scmean=scm2=0;return;}
 if(!strcmp(s,"=")||!strcmp(s,"M+")||!strcmp(s,"M-")||!strcmp(s,"SD+")){
  if(current(&v)){
   if(!strcmp(s,"M+"))scmem+=v;
   if(!strcmp(s,"M-"))scmem-=v;
   if(!strcmp(s,"SD+"))scadd(v);
   result(v);
  }return;
 }
 if(!strcmp(s,"Mean")||!strcmp(s,"s")||!strcmp(s,"sigma")||!strcmp(s,"n")){
  if(!strcmp(s,"n"))result((double)scn);
  else if(scn>0&&!strcmp(s,"Mean"))result(scmean);
  else if(scn>1&&!strcmp(s,"s"))result(sqrt(scm2/(scn-1)));
  else if(scn>0&&!strcmp(s,"sigma"))result(sqrt(scm2/scn));
  else {strcpy(answer,"No statistical data");error=1;}return;
 }
 if(fresh){entry[0]=0;if(strchr("+-*/^%",s[0])&&strlen(s)==1||!strcmp(s,"x^2")||!strcmp(s,"x^y")||!strcmp(s,"n!")||!strcmp(s,"+/-")){sprintf(entry,"%.15g",scans);}fresh=0;}
 if(error){error=0;strcpy(answer,"");}
 if(!strcmp(s,"MR"))t="mem";
 else if(!strcmp(s,"Ans"))t="ans";
 else if(!strcmp(s,"x^2"))t="^2";
 else if(!strcmp(s,"x^y"))t="^";
 else if(!strcmp(s,"n!"))t="!";
 else if(!strcmp(s,"EE"))t="e";
 else if(!strcmp(s,"+/-")){if(!*entry){append("-");return;}if(strlen(entry)<sizeof(entry)-4){char tmp[256];sprintf(tmp,"-(%s)",entry[0]?entry:"0");strcpy(entry,tmp);}return;}
 else if(!strcmp(s,"1/x"))t="inv(";
 else if(!strcmp(s,"10^x"))t="ten(";
 else if(strlen(s)>1&&strcmp(s,"pi")){sprintf(b,"%s(",s);t=b;}
 append(t);
}
static void calculator(){
 int i,cw=(W-16)/NC,ch=(H-84)/NR,x,y,bg,n;char mode[70],*k;
 rect(0,0,W,H,chrome);box(8,8,W-16,66,white);
 sprintf(mode,"%s   M:%s  SD:%ld",scmode==0?"DEG":scmode==1?"RAD":"GRAD",scmem?"set":"0",scn);
 str(12,12,mode,black,white);n=max(1,(W-24)/CW);
 str(12,31,entry+max(0,(int)strlen(entry)-n),black,white);
 str(max(12,W-16-strlen(answer)*CW),50,answer,black,white);
 for(i=0;i<NC*NR;i++){x=8+(i%NC)*cw;y=80+(i/NC)*ch;bg=i<6||i%NC==3?near(0xc1cde0L):white;
 k=i==0?(scmode==0?"DEG":scmode==1?"RAD":"GRAD"):keys[i];
 box(x,y,cw-3,ch-3,bg);str(x+max(1,(cw-3-strlen(k)*CW)/2),y+max(1,(ch-CH)/2),k,black,bg);}
}
#define MAXFS 12
static struct fsrow{char name[48];long avail,total,used;} fs[MAXFS];
static int nf,loadok,historyn; static double loads[3],history[60];
static time_t last=0,fs_last=0,swap_last=0;
static int memok,cpuok,swapok,prevok,runq,diskwait,pagewait;
static long ramtotal,ramfree,swtotal,swfree;
static unsigned long prevcpu[9];
static double busy;
extern int pstat();
/* HP-UX 7.0 s300 private ABI. These two read-only requests copy
 * fixed 64- and 152-byte records. Offsets verified against this kernel.
 * Larger aligned buffers avoid relying on unpublished C structure layouts. */
static int native_sample(){
    union {long l[128];double d[64];} s,d;
    unsigned long delta[9],sum=0; int i;
    memset((char *)&s,0,sizeof(s));memset((char *)&d,0,sizeof(d));
    if(pstat(5,&s,0,0)<0||pstat(6,&d,0,0)<0)return 0;
    if(s.l[4]!=4096||s.l[3]<=0||s.l[3]>1000000L)return 0;
    if(d.l[16]>=0&&d.l[16]<=s.l[3]){
        ramtotal=s.l[3]*4L;ramfree=d.l[16]*4L;memok=1;
    }
    for(i=0;i<9;i++){delta[i]=(unsigned long)d.l[17+i]-prevcpu[i];
        sum+=delta[i];prevcpu[i]=(unsigned long)d.l[17+i];}
    if(prevok&&sum&&sum<1000000L){busy=100.0*(sum-delta[3])/sum;cpuok=1;}
    prevok=1;runq=d.l[3];diskwait=d.l[4];pagewait=d.l[5];
    for(i=0;i<3;i++)loads[i]=d.d[16+i];
    if(loads[0]>=0&&loads[0]<10000&&loads[1]>=0&&loads[1]<10000&&loads[2]>=0&&loads[2]<10000)loadok=1;
    return 1;
}
static void sample(){
    FILE *f;char line[256],*p;long a,t,u;int i;time_t now=time((time_t *)0);
    loadok=memok=cpuok=0;
    if(!native_sample()){
        prevok=0;f=popen("/usr/bin/uptime","r");if(f){if(fgets(line,sizeof(line),f)&&(p=strstr(line,"load average:")))if(sscanf(p+13,"%lf, %lf, %lf",&loads[0],&loads[1],&loads[2])==3)loadok=1;pclose(f);}
    }
    if(loadok){if(historyn==60){for(i=1;i<60;i++)history[i-1]=history[i];historyn--;}history[historyn++]=loads[0];}
    if(!swap_last||now-swap_last>=30||now<swap_last){
        swap_last=now;swapok=0;
        if(access("/usr/bin/wmon-swap",1)==0){
            f=popen("/usr/bin/wmon-swap 2>/dev/null","r");
            if(f){if(fgets(line,sizeof(line),f)&&sscanf(line,"SWAP %ld %ld",&t,&a)==2&&t>0&&a>=0&&a<=t){swtotal=t;swfree=a;swapok=1;}pclose(f);}
        }
    }
    if(fs_last&&now>=fs_last&&now-fs_last<60)return;
    fs_last=now;
    nf=0; f=popen("/bin/df -t","r"); if(f){
        while(nf<MAXFS&&fgets(line,sizeof(line),f)){
            if(line[0]!='/'||!(p=strchr(line,')')))continue;
            if(sscanf(p+2,"%ld",&a)!=1)continue;
            if(sscanf(line,"%47s",fs[nf].name)!=1)continue;
            if(!fgets(line,sizeof(line),f)||sscanf(line,"%ld",&t)!=1)continue;
            if(!fgets(line,sizeof(line),f)||sscanf(line,"%ld",&u)!=1)continue;
            if(t>0&&a>=0&&u>=0&&(a>0||u>0)){fs[nf].avail=a;fs[nf].total=t;fs[nf].used=u;nf++;}
        }pclose(f);
    }
}
static void meter(y,name,ok,used,total)
int y,ok;char *name;long used,total;
{
    char b[96];int cw=W-140;double frac;
    str(8,y,name,black,white);
    if(!ok||total<=0){str(112,y,"Unavailable",black,white);return;}
    frac=(double)used/total;if(frac<0||frac>1)return;
    box(112,y,cw,18,chrome);
    rect(113,y+1,(int)((cw-2)*frac),16,near(frac>.9?0xaa352bL:0x327d45L));
    sprintf(b,"%3d%%",(int)(frac*100+0.5));str(W-40,y,b,black,white);
    sprintf(b,"%.1f / %.1f MB",used/1024.0,total/1024.0);str(112,y+21,b,black,white);
}
static void monitor(){
    char b[96];int i,x,y,h=70,gw=W-54,gy=40,v,cw=(W-140),rows;double scale=1.0,frac;
    rect(0,0,W,H,white);
    if(loadok)sprintf(b,"Load: %.2f  %.2f  %.2f (1/5/15m)",loads[0],loads[1],loads[2]);else strcpy(b,"Load unavailable");
    str(8,8,b,black,white);
    if(cpuok){sprintf(b,"CPU %.1f%% busy; run %d, disk %d, page %d",busy,runq,diskwait,pagewait);str(8,24,b,black,white);}
    else str(8,24,"CPU: awaiting sample",black,white);
    for(i=0;i<historyn;i++)if(history[i]>scale)scale=history[i];
    box(42,gy,gw,h,chrome);sprintf(b,"%.1f",scale);str(3,gy,b,black,white);str(8,gy+h-16,"0",black,white);
    for(i=0;i<historyn;i++){x=43+(60-historyn+i)*(gw-2)/60;v=(int)(history[i]*(h-2)/scale);if(v>0)rect(x,gy+h-1-v,max(1,(gw-2)/60),v,near(0x327d45L));}
    str(42,gy+h+3,"1-min load, 5s samples",black,white);
    meter(gy+h+29,"RAM nonfree",memok,ramtotal-ramfree,ramtotal);
    meter(gy+h+73,"Swap used",swapok,swtotal-swfree,swtotal);
    str(8,gy+h+119,"Filesystem usage (used / usable)",black,white);
    y=gy+h+141;rows=(H-y-5)/29;
    for(i=0;i<nf&&i<rows;i++){
        frac=(double)fs[i].used/((double)fs[i].avail+fs[i].used);if(frac<0||frac>1)frac=0;
        str(8,y,fs[i].name,black,white);box(112,y,cw,18,chrome);
        rect(113,y+1,(int)((cw-2)*frac),16,near(frac>.9?0xaa352bL:0x327d45L));
        sprintf(b,"%3d%%",(int)(frac*100+0.5));str(W-40,y,b,black,white);y+=29;
    }
    if(nf==0)str(8,y,"Filesystem data unavailable",black,white);
    else if(i<nf)str(8,H-19,"Enlarge for remaining filesystems",black,white);
}
static void click(x,y) int x,y;{
    int i,j,cw,ch;
    if(kind==0){if(y<32&&x<48)monthmove(-1);else if(y<32&&x>W-48)monthmove(1);else if(y>=H-26){today();year=cy;month=cm;}}
    if(kind==1){cw=(W-16)/NC;ch=(H-84)/NR;if(cw>0&&ch>0&&x>=8&&y>=80){i=(x-8)/cw;j=(y-80)/ch;if(i<NC&&j<NR)calcinput(keys[j*NC+i]);}}
}
static void key(c,k) int c,k;{
    char b[2];if(c&K_UP)return;
    if(c&K_SPECIAL){if(kind!=1)return;if(k==K_ENTER||k==K_RETURN||k==K_NP_ENTER)k=13;else if(k==K_BACKSPACE||k==K_DELETE_CHAR)k=8;else if(k==K_STOP)k=27;else return;c &= ~K_CONTROL_B;}
    if(c&K_CONTROL_B&&k>=64&&k<128)k&=31;
    if(k==17){alive=0;return;}
    if(kind==0){if(k=='<'||k=='p')monthmove(-1);else if(k=='>'||k=='n')monthmove(1);else if(k=='t'){today();year=cy;month=cm;}}
    if(kind==1){if(k==13)k='=';if(k==27||k=='c')k='C';if(k==8||k==127)calcinput("BS");else if(strchr("0123456789.+-*/=%C()^!",k)&&k){b[0]=k;b[1]=0;calcinput(b);}}
}
static void packet(p) struct event_code *p;{
    int c=p->control_byte,k=p->data_byte,x,y,w,h,px,py,rw,rh;
    if(c&K_EVENT){switch(p->event_byte){case K_DESTROY:alive=0;return;case K_REPAINT:case K_ICON_EXP:redraw_needed=1;return;
    case K_SIZE_LR_CT:if(!wgetcoords(gd,&x,&y,&w,&h,&px,&py,&rw,&rh)&&w>0&&h>0&&w<=RW&&h<=RH){W=w;H=h;redraw_needed=1;}return;
    case K_BUTTON:break;default:return;}}
    if(k==K_BUTTON1&&(c&(K_EVENT|K_SPECIAL))){if(!(c&K_UP)){wtop(gd,TRUE);wselect(gd,TRUE);click(p->x,p->y);redraw_needed=1;}}
    else if(!(c&K_EVENT)){key(c,k);redraw_needed=1;}
}
int main(argc,argv) int argc;char **argv;{
    struct event_code packets[25];struct timeval tv;int n,i;time_t now;char *name;
    if(argc==2&&!strcmp(argv[1],"-test-science"))return sctest();
    name=strrchr(argv[0],'/');name=name?name+1:argv[0];
    if(!strcmp(name,"w9calc")){kind=1;W=420;H=410;}
    else if(!strncmp(name,"w9mon",5)){kind=2;W=420;H=410;}
    else {kind=0;W=340;H=270;today();year=cy;month=cm;}
    signal(SIGINT,stop);signal(SIGTERM,stop);signal(SIGHUP,stop);
    if(openwin()<0){perror("desktop window");closewin();return 1;}
    wsetlabel(gd,kind==0?"W9 Calendar":kind==1?"W9 Calculator":"W9 Monitor");
    while(alive){
        n=winput_read(wd,packets,25);for(i=0;i<n&&alive;i++)packet(&packets[i]);
        now=time((time_t *)0);
        if(kind==2&&(now-last>=5||now<last)){sample();last=now;redraw_needed=1;}
        if(kind==0&&(now-last>=60||now<last)){last=now;redraw_needed=1;}
        if(alive&&redraw_needed){if(W<200||H<200||(kind==2&&(W<350||H<310))||(kind==1&&(W<350||H<360))){rect(0,0,W,H,white);str(8,8,"Enlarge window",black,white);}
            else if(kind==0)calendar();else if(kind==1)calculator();else monitor();
            make_picture_current(gd);redraw_needed=0;}
        if(alive)w9wait(wd,kind==2?w9until(last+5):kind==0?w9until(last+60):W9_IDLE,n);
    }closewin();return 0;
}

