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



#include "w9font.h"
#include "w9files.h"
#define CAP 16384
#define TOP 62
#define BOT 24
typedef struct {unsigned char c,size,style;} Char;
static Char doc[CAP],clip[CAP],temp[CAP];
static int sbtop=-1,sbmax=-1,sbvis=-1;
static int len,pos,anchor,clips,fmt=W9F_DEFAULT,style,changed,mode,top,lines,visible;
static int xx[CAP+1],ln[CAP+1],ls[CAP+1],lh[CAP+1];
static W9Files picker;
static char path[256]="document.w9w",notice[100]="Drag to select; Shift+arrows; Ctrl+A selects all.";
static int minsel(){return min(pos,anchor);}
static int maxsel(){return max(pos,anchor);}
static void msg(s) char *s;{strncpy(notice,s,99);notice[99]=0;redraw_needed=1;}
/* Bounded snapshot history; typing groups expire after two seconds. */
#define HIST 8
typedef struct {Char *data;int n,p,a,f,s,t;} History;
static History undo[HIST],redo[HIST];
static int nu,nr,typing,typedpos;
static time_t typedat;
static void clearhist(h,n) History *h;int *n;{
 int i;for(i=0;i<*n;i++)free(h[i].data);*n=0;
}
static int pushhist(h,n) History *h;int *n;{
 History v;v.data=(Char *)malloc((len?len:1)*sizeof(Char));
 if(!v.data){msg("Not enough memory for undo");return 0;}
 memcpy(v.data,doc,len*sizeof(Char));v.n=len;v.p=pos;v.a=anchor;v.f=fmt;v.s=style;v.t=top;
 if(*n==HIST){free(h[0].data);memmove(h,h+1,(HIST-1)*sizeof(History));(*n)--;}
 h[(*n)++]=v;return 1;
}
static void reset_history(){clearhist(undo,&nu);clearhist(redo,&nr);typing=0;}
static int remember(group) int group;{
 time_t now=time(0);
 if(group&&typing&&pos==typedpos&&pos==anchor&&now-typedat<=2){typedat=now;return 1;}
 typing=0;if(!pushhist(undo,&nu))return 0;
 clearhist(redo,&nr);typing=group;typedat=now;return 1;
}
static void restore(back) int back;{
 History *h=back?undo:redo,*other=back?redo:undo,v;
 int *n=back?&nu:&nr,*m=back?&nr:&nu;
 typing=0;if(!*n){msg(back?"Nothing to undo":"Nothing to redo");return;}
 if(!pushhist(other,m))return;
 v=h[--*n];memcpy(doc,v.data,v.n*sizeof(Char));free(v.data);
 len=v.n;pos=v.p;anchor=v.a;fmt=v.f;style=v.s;top=v.t;changed=1;
 msg(back?"Undo":"Redo");
}
static void cutsel(){int a=minsel(),b=maxsel();if(a!=b){memmove(doc+a,doc+b,(len-b)*sizeof(Char));len-=b-a;pos=anchor=a;changed=1;}}
static void insert(c) int c;{if(len-(maxsel()-minsel())>=CAP){msg("Document full");return;}if(!remember(c!='\n'))return;cutsel();memmove(doc+pos+1,doc+pos,(len-pos)*sizeof(Char));doc[pos].c=c;doc[pos].size=fmt;doc[pos].style=style;len++;anchor=++pos;typedpos=pos;changed=1;}
static void copy(cut) int cut;{clips=maxsel()-minsel();if(clips){memcpy(clip,doc+minsel(),clips*sizeof(Char));if(cut&&remember(0))cutsel();msg(cut?"Cut":"Copied");}}
static void paste(){if(!clips)return;if(len-maxsel()+minsel()+clips>CAP){msg("Document full");return;}if(!remember(0))return;cutsel();memmove(doc+pos+clips,doc+pos,(len-pos)*sizeof(Char));memcpy(doc+pos,clip,clips*sizeof(Char));len+=clips;pos+=clips;anchor=pos;changed=1;}
static void setfmt(sz,bit) int sz,bit;{int i;if(pos!=anchor&&!remember(0))return;typing=0;if(sz){fmt=max(0,min(W9FS-1,fmt+sz));for(i=minsel();i<maxsel();i++){doc[i].size=fmt;changed=1;}}if(bit){style^=bit;for(i=minsel();i<maxsel();i++){if(style&bit)doc[i].style|=bit;else doc[i].style &= ~bit;changed=1;}}}
static void layoutdoc(){
 int x=0,l=0,i,j,w=W-24,z,h,word;
 ls[0]=0;lh[0]=w9fh[fmt]+3;
 for(i=0;i<len;i++){
  z=doc[i].size;h=w9fh[z]+3;
  if(doc[i].c!=' '&&doc[i].c!='\n'&&(i==0||doc[i-1].c==' '||doc[i-1].c=='\n')){
   word=0;for(j=i;j<len&&doc[j].c!=' '&&doc[j].c!='\n'&&word<=w;j++)word+=w9fw[doc[j].size];
   if(x&&word<=w&&x+word>w){ls[++l]=i;lh[l]=h;x=0;}
  }
  if(doc[i].c!='\n'&&x&&x+w9fw[z]>w){ls[++l]=i;lh[l]=h;x=0;}
  ln[i]=l;xx[i]=x;lh[l]=max(lh[l],h);
  if(doc[i].c=='\n'){ls[++l]=i+1;lh[l]=w9fh[fmt]+3;x=0;}else x+=w9fw[z];
 }
 xx[len]=x;ln[len]=l;lines=l+1;top=max(0,min(top,lines-1));
}
static int fitlines(t) int t;{int y=0,i;for(i=t;i<lines&&y+lh[i]<=H-TOP-BOT;i++)y+=lh[i];return max(1,i-t);}
static void reveal(){layoutdoc();if(ln[pos]<top)top=ln[pos];while(ln[pos]>=top+fitlines(top)&&top<lines-1)top++;}
static void moveto(i,shift) int i,shift;{typing=0;pos=max(0,min(len,i));if(!shift)anchor=pos;if(pos<len){fmt=doc[pos].size;style=doc[pos].style;}else if(pos){fmt=doc[pos-1].size;style=doc[pos-1].style;}reveal();}
static int target(l,x) int l,x;{int i,end;l=max(0,min(lines-1,l));end=l+1<lines?ls[l+1]:len;if(end>ls[l]&&doc[end-1].c=='\n')end--;for(i=ls[l];i<end;i++)if(x<xx[i]+w9fw[doc[i].size]/2)return i;return end;}
static FILE *out(path,tmp) char *path,*tmp;{char *s=strrchr(path,'/');int n=s?s-path+1:0,fd;if(n>225)return 0;if(n)memcpy(tmp,path,n);sprintf(tmp+n,".w9w%ld",(long)getpid());fd=open(tmp,O_WRONLY|O_CREAT|O_EXCL,0600);return fd<0?0:fdopen(fd,"wb");}
static int finish(f,tmp,p) FILE *f;char *tmp,*p;{int bad=ferror(f);if(fclose(f))bad=1;if(!bad&&rename(tmp,p)==0)return 1;unlink(tmp);return 0;}
static int saveword(p) char *p;{
 char tmp[256];FILE *f=out(p,tmp);int i;if(!f)return 0;
 fprintf(f,"W9WORD 1 %d\n",len);for(i=0;i<len;i++){fputc(doc[i].c,f);fputc(doc[i].size,f);fputc(doc[i].style,f);}
 return finish(f,tmp,p);
}
static int savertf(p) char *p;{
 char tmp[256];FILE *f=out(p,tmp);int i,sz= -1,st= -1;if(!f)return 0;
 fputs("{\\rtf1\\ansi\\deff0{\\fonttbl{\\f0\\fmodern Courier;}}\\f0 ",f);
 for(i=0;i<len;i++){
 if(doc[i].size!=sz){sz=doc[i].size;fprintf(f,"\\fs%d ",w9fh[sz]*3/2);}
 if(doc[i].style!=st){st=doc[i].style;fputs(st&1?"\\b1":"\\b0",f);fputs(st&2?"\\i1":"\\i0",f);fputs(st&4?"\\ul ":"\\ulnone ",f);}
 if(doc[i].c=='\n')fputs("\\par\n",f);else {if(strchr("{}\\",doc[i].c))fputc('\\',f);fputc(doc[i].c,f);}}
 fputs("}\n",f);
 return finish(f,tmp,p);
}
static int markdown(p) char *p;{
 int n=strlen(p);return (n>=3&&!strcmp(p+n-3,".md"))||(n>=9&&!strcmp(p+n-9,".markdown"));
}
static int mdput(n,c,z,st) int *n,c,z,st;{
 if(*n>=CAP)return 0;temp[*n].c=c;temp[*n].size=z;temp[*n].style=st;(*n)++;return 1;
}
static char mdline[CAP+1];
static int mdinline(p,e,n,z,st,depth) char *p,*e;int *n,z,st,depth;{
 char *q,*b;int k,bit,c;
 while(p<e){
  c=(unsigned char)*p;
  if(c=='\\'&&p+1<e&&strchr("\\*_#`[]!<>-",p[1])){p++;c=*p++;}
  else if(depth<8&&(*p=='*'||*p=='_')){
   k=1;while(k<3&&p+k<e&&p[k]==*p)k++;
   bit=k==3?3:k==2?1:2;
   q=p+k;while(q+k<=e){if(*q==*p&&!strncmp(q,p,k)&&q>p+k)break;q++;}
   if(q+k<=e){if(!mdinline(p+k,q,n,z,st|bit,depth+1))return 0;p=q+k;continue;}
   p++;
  }else p++;
  if(c=='\t')c=' ';
  if(c<32||c>126)return 0;
  if(!mdput(n,c,z,st))return 0;
 }
 return 1;
}
static int loadmd(f,n) FILE *f;int *n;{
 int l,h,z,newline;char *p;
 *n=0;
 while(fgets(mdline,sizeof(mdline),f)){
  l=strlen(mdline);newline=l&&mdline[l-1]=='\n';if(newline)mdline[--l]=0;
  if(l&&mdline[l-1]=='\r')mdline[--l]=0;
  if(!newline&&!feof(f)&&l==CAP)return 0;
  p=mdline;h=0;while(h<6&&p[h]=='#')h++;
  z=W9F_DEFAULT;if(h&&p[h]==' '){p+=h+1;z=h==1?5:h==2?4:3;}
  if(!mdinline(p,mdline+l,n,z,0,0))return 0;
  if(newline&&!mdput(n,'\n',W9F_DEFAULT,0))return 0;
 }
 return !ferror(f);
}
static void mdstyle(f,s) FILE *f;int s;{
 if((s&3)==3)fputs("***",f);else if(s&1)fputs("**",f);else if(s&2)fputc('*',f);
}
static int savemd(p) char *p;{
 char tmp[256];FILE *f=out(p,tmp);int i,j,e,z,st=0,c,k,heading;
 if(!f)return 0;
 for(i=0;i<len;i=e+1){
  e=i;while(e<len&&doc[e].c!='\n')e++;
  z=doc[i].size;heading=z>=3&&i<e;
  for(j=i;j<e;j++)if(doc[j].size!=z)heading=0;
  if(heading)fputs(z==5?"# ":z==4?"## ":"### ",f);
  st=0;
  for(j=i;j<e;j++){
   c=doc[j].c;k=doc[j].style&3;
   if(k!=st){mdstyle(f,st);mdstyle(f,k);st=k;}
   if(strchr("\\*_#`[]!<>",c))fputc('\\',f);
   fputc(c,f);
  }
  mdstyle(f,st);if(e<len)fputc('\n',f);
 }
 return finish(f,tmp,p);
}
static int load(p) char *p;{
 FILE *f;char h[80];int n=0,i,c,z,s;
 f=fopen(p,"rb");if(!f)return 0;
 if(markdown(p)){if(!loadmd(f,&n))goto bad;}else if(fgets(h,sizeof(h),f)&&!strncmp(h,"W9WORD ",7)){
  if(sscanf(h,"W9WORD 1 %d",&n)!=1||n<0||n>CAP)goto bad;
  for(i=0;i<n;i++){c=fgetc(f);z=fgetc(f);s=fgetc(f);if((c!='\n'&&(c<32||c>126))||z<0||z>=W9FS||s<0||s>7)goto bad;temp[i].c=c;temp[i].size=z;temp[i].style=s;}
  if(fgetc(f)!=EOF)goto bad;
 }else {rewind(f);while((c=fgetc(f))!=EOF){if(c=='\r')continue;if(c=='\t')c=' ';if(n>=CAP||(c!='\n'&&(c<32||c>126)))goto bad;temp[n].c=c;temp[n].size=W9F_DEFAULT;temp[n++].style=0;}}
 if(ferror(f))goto bad;fclose(f);memcpy(doc,temp,n*sizeof(Char));len=n;pos=anchor=top=changed=0;reset_history();return 1;
bad:fclose(f);return 0;
}
static int testword(){char p[80],r[80],hdr[16];FILE *f;int ok; sprintf(p,"/tmp/w9w%ld",(long)getpid());sprintf(r,"/tmp/w9r%ld",(long)getpid());insert('A');insert('B');anchor=0;setfmt(1,1);copy(0);pos=anchor=2;paste();ok=len==4&&doc[2].style==1&&doc[2].size==3&&saveword(p)&&savertf(r);f=fopen(r,"r");if(!f)ok=0;else {ok=ok&&fgets(hdr,sizeof(hdr),f)&&!strncmp(hdr,"{\\rtf1",6);fclose(f);}len=0;ok=ok&&load(p)&&len==4&&doc[3].c=='B'&&doc[3].style==1;unlink(p);unlink(r);puts(ok?"W9 Word model/save/RTF PASS":"W9 Word regression FAIL");return ok?0:1;}
static int testextra(){
 char p[100];FILE *f;int ok;
 reset_history();len=pos=anchor=0;fmt=W9F_DEFAULT;style=0;
 insert('a');insert('b');restore(1);ok=len==0;restore(0);ok=ok&&len==2;
 anchor=0;setfmt(1,1);restore(1);ok=ok&&doc[0].style==0;restore(0);ok=ok&&doc[0].style==1;
 sprintf(p,"/tmp/w9-markdown-%ld.md",(long)getpid());f=fopen(p,"w");if(!f)return 1;
 fputs("# Heading\n**Bold** and *italic*\n- item\n",f);fclose(f);
 ok=ok&&load(p)&&doc[0].size==5&&doc[8].style==1&&savemd(p)&&load(p)&&doc[0].size==5&&doc[8].style==1;
 unlink(p);puts(ok?"W9 Word undo/redo and Markdown PASS":"W9 Word extra regression FAIL");return ok?0:1;
}
static int menu;
static char *fileitems[]={"New","Open...","Save As...","Export RTF...","Export Markdown...","Quit"};
static char *edititems[]={"Cut","Copy","Paste","Select All","Undo  Ctrl+Z","Redo  Ctrl+Y"};
static char *formatitems[]={"Bold","Italic","Underline","Smaller font","Larger font"};
static int fileacts[]={0,1,2,3,16,12},editacts[]={4,5,6,13,14,15},formatacts[]={7,8,9,10,11};
static void drawmenu(){
 int x=menu==1?4:menu==2?60:116,n=menu==3?5:6,i;
 char **items=menu==1?fileitems:menu==2?edititems:formatitems;
 box(x,25,184,n*22+4,chrome);
 for(i=0;i<n;i++)str(x+6,28+i*22,items[i],black,chrome);
}
static unsigned char *lastpix;static int lastw,lasth,oldmode,invalid=1;
static void display(){
 unsigned char *pixels;long bytes;int i,j,k,l,x,y,w,h,bg,fg,a=minsel(),b=maxsel(),end,th,sw,sh,cx,cy,st,first,last;char s[100];W9Font *f;
 if(menu)invalid=1;
 if(invalid||lastw!=W-12||lasth!=H-TOP-BOT||oldmode)rect(0,0,W,H,chrome);
 else {rect(0,0,W,TOP,chrome);rect(0,H-BOT,W,BOT,chrome);}
 if(W<360||H<200){str(8,8,"Enlarge W9 Word",black,chrome);make_picture_current(gd);redraw_needed=0;invalid=1;return;}
 rect(0,0,W,26,chrome);rect(0,25,W,1,black);
 str(10,5,"File",menu==1?white:black,menu==1?black:chrome);
 str(70,5,"Edit",menu==2?white:black,menu==2?black:chrome);
 str(126,5,"Format",menu==3?white:black,menu==3?black:chrome);
 sprintf(s,"Text %dx%d   %s%s%s",w9fw[fmt],w9fh[fmt],style&1?"Bold ":"",style&2?"Italic ":"",style&4?"Underline":"");str(8,34,s,black,chrome);
 layoutdoc();visible=fitlines(top);w=W-12;h=H-TOP-BOT;bytes=(long)w*h;
 pixels=(unsigned char *)malloc(bytes);if(!pixels){str(8,TOP,"Not enough memory",black,chrome);return;}
 memset(pixels,white,bytes);y=0;
 for(l=top;l<lines&&y+lh[l]<=h;l++){
  end=l+1<lines?ls[l+1]:len;
  for(i=ls[l];i<end;i++){
   if(doc[i].c=='\n')continue;
   f=w9font(doc[i].size,doc[i].style);x=6+xx[i];th=w9fh[doc[i].size];st=doc[i].style;
   bg=i>=a&&i<b?black:white;fg=bg==black?white:black;
   for(j=0;j<th&&y+j<h;j++)for(k=0;k<w9fw[doc[i].size]&&x+k<w;k++)pixels[(long)(y+j)*w+x+k]=(w9fbit(f,doc[i].c,k,j)||((st&4)&&j==th-1))?fg:bg;
  }
  if(ln[pos]==l){cx=6+xx[pos];for(j=0;j<lh[l]-2&&y+j<h;j++)if(cx<w)pixels[(long)(y+j)*w+cx]=near(0x2059adL);}
  y+=lh[l];
 }
 first=0;last=h-1;
 if(!invalid&&!oldmode&&lastpix&&lastw==w&&lasth==h){while(first<h&&!memcmp(lastpix+(long)first*w,pixels+(long)first*w,w))first++;while(last>=first&&!memcmp(lastpix+(long)last*w,pixels+(long)last*w,w))last--;}
 if(last>=first)dcblock_write(gd,6,TOP+first,w,last-first+1,pixels+(long)first*w,FALSE);
 if(lastpix)free(lastpix);lastpix=pixels;lastw=w;lasth=h;oldmode=mode;invalid=0;
 if(top!=sbtop||lines!=sbmax||visible!=sbvis){sbtop=top;sbmax=lines;sbvis=visible;
 if(lines>visible)wscroll_set(gd,SCROLLBAR_V,SCROLLBAR_USERMODE|SCROLLBAR_ARROWS|SCROLLBAR_ELEVATOR|SCROLLBAR_SCALE,top,0,max(1,lines-1),max(1,visible));
 else wscroll_set(gd,SCROLLBAR_V,SCROLLBAR_USERMODE,0);}
 str(8,H-20,notice,black,chrome);if(changed)str(W-24,H-20,"*",black,chrome);
 if(menu&&!mode)drawmenu();
 if(mode==1||mode==2||mode==3||mode==7)wf_draw(&picker,gd,W,H,black,white,chrome);
 if(mode>=4&&mode!=7){box(8,H-56,W-16,30,white);str(12,H-48,mode==4?"Discard changes? Enter / Esc":mode==5?"Overwrite? Enter / Esc":"Discard and quit? Enter / Esc",black,white);}
 make_picture_current(gd);redraw_needed=0;
}
static int pending,drag;
static void enddrag(){if(drag){drag=0;winput_conf(wd,K_TRACK,0);}}
static void mark(x,y,extend) int x,y,extend;{
 int l,t;
 layoutdoc();
 if(y<TOP){if(top>0)top--;y=TOP;}
 if(y>=H-BOT){if(top<lines-1)top++;y=H-BOT-1;}
 t=TOP;
 for(l=top;l<lines-1&&t+lh[l]<=y;l++)t+=lh[l];
 moveto(target(l,x-12),extend);
 redraw_needed=1;
}

static void choose(m) int m;{mode=m;wf_start(&picker,m!=1,m==3?"document.rtf":m==7?"document.md":path,"*",256);}
static void action(m) int m;{
 menu=0;invalid=1;
 typing=0;if(m==14||m==15){restore(m==14);reveal();return;}if(m==13){anchor=0;pos=len;reveal();return;}
 if(m==0||m==1||m==12){if(changed){pending=m;mode=m==12?6:4;return;}if(m==0){reset_history();len=pos=anchor=top=0;strcpy(path,"document.w9w");msg("New document");}else if(m==12)alive=0;else choose(1);}
 else if(m==16)choose(7);else if(m==2||m==3)choose(m);
 else if(m==4)copy(1);else if(m==5)copy(0);else if(m==6)paste();else if(m<10)setfmt(0,1<<(m-7));else setfmt(m==10?-1:1,0);
}
static void accept(r) int r;{
 int m=mode;if(r<0){mode=0;msg("Cancelled");}else if(r>0){
 if(m==1){if(load(picker.path)){strcpy(path,picker.path);mode=0;msg("Opened");}else strcpy(picker.message,"Not a W9 Word or ASCII file");}
 else if(access(picker.path,0)==0){pending=m;mode=5;}
 else if((m==3?savertf(picker.path):m==7?savemd(picker.path):saveword(picker.path))){if(m==2){strcpy(path,picker.path);changed=0;}mode=0;msg("Saved");}
 else strcpy(picker.message,"Save failed");
 }}
static void keyword(c,k) int c,k;{
 int shift=c&K_SHIFT_B;if(c&K_UP)return;
 if(c&K_SPECIAL){
 if(!mode&&(k==K_LEFT_ARROW||k==K_RIGHT_ARROW||k==K_UP_ARROW||k==K_DOWN_ARROW)){
 layoutdoc();if(k==K_LEFT_ARROW||k==K_RIGHT_ARROW)moveto(pos+(k==K_LEFT_ARROW?-1:1),shift);else moveto(target(ln[pos]+(k==K_UP_ARROW?-1:1),xx[pos]),shift);return;}
 if(k==K_ENTER||k==K_RETURN||k==K_NP_ENTER)k=13;else if(k==K_DELETE_CHAR)k=127;else if(k==K_BACKSPACE)k=8;else if(k==K_STOP)k=27;else return;c &= ~K_CONTROL_B;
 }
 if(c&K_CONTROL_B&&k>=64&&k<128)k&=31;
 if(mode>=4&&mode!=7){if(k==27){mode=0;msg("Cancelled");}else if(k==13||k==10){if(mode==4){mode=0;if(pending==0){changed=0;action(0);}else choose(1);}else if(mode==6)alive=0;else {if((pending==3?savertf(picker.path):pending==7?savemd(picker.path):saveword(picker.path))){if(pending==2){strcpy(path,picker.path);changed=0;}msg("Saved");}else msg("Save failed");mode=0;}}return;}
 if(mode){accept(wf_key(&picker,k));return;}
 if(menu){menu=0;invalid=1;if(k==27)return;}
 if(k==26||k==25){restore(k==26);reveal();return;}if(k!=8&&k!=127&&!(k>=32&&k<127))typing=0;
 if(k==17)action(12);else if(k==1){anchor=0;pos=len;}else if(k==3)copy(0);else if(k==24)copy(1);else if(k==22)paste();else if(k==19)action(2);else if(k==15)action(1);else if(k==2)setfmt(0,1);else if(k==9)insert(' ');else if(k==8||k==127){if(pos==anchor&&((k==8&&pos==0)||(k==127&&pos==len)))return;if(!remember(0))return;if(pos==anchor){if(k==8&&pos>0)anchor=pos-1;else if(k==127&&pos<len)anchor=pos+1;}cutsel();}else if(k==13||k==10)insert('\n');else if(k>=32&&k<127)insert(k);
 reveal();
}
static void packet(p) struct event_code *p;{
 int c=p->control_byte,k=p->data_byte,x,y,w,h,px,py,rw,rh;
 if(c&K_EVENT)switch(p->event_byte){
 case K_DESTROY:enddrag();alive=0;return;
 case K_SIZE_LR_CT:enddrag();invalid=1;sbtop= -1;if(!wgetcoords(gd,&x,&y,&w,&h,&px,&py,&rw,&rh)&&w>0&&h>0){W=w;H=h;reveal();}break;
 case K_SB_ARROW:if(!mode)top=max(0,min(lines-1,top+p->y));break;
 case K_ELEV_CT:if(!mode&&p->x==SCROLLBAR_V)top=max(0,min(lines-1,p->y));break;
 case K_ICON_EXP:case K_REPAINT:invalid=1;break;
 case K_USELECTED:case K_OVERFLOW:enddrag();if(menu){menu=0;invalid=1;}break;
 case K_MOUSE_MOVE:if(drag)mark(p->x,p->y,1);return;
 case K_BUTTON:break;
 default:return;
 }
 if(k==K_BUTTON1&&(c&(K_EVENT|K_SPECIAL))&&(!(c&K_EVENT)||p->event_byte==K_BUTTON)){
  if(c&K_UP){if(drag)mark(p->x,p->y,1);enddrag();}
  else {
   enddrag();wtop(gd,TRUE);wselect(gd,TRUE);x=p->x;y=p->y;
   if(mode>0&&(mode<4||mode==7))accept(wf_click(&picker,x,y));
   else if(!mode&&y<26&&W>=360){
    int m=x<56?1:x<116?2:x<196?3:0;
    menu=menu==m?0:m;invalid=1;
   }else if(!mode&&menu){
    int l=menu==1?4:menu==2?60:116,n=menu==3?5:6;
    int *acts=menu==1?fileacts:menu==2?editacts:formatacts;
    if(inside(x,y,l,27,184,n*22))action(acts[(y-27)/22]);
    menu=0;invalid=1;
   }
   else if(!mode&&W>=360&&H>=200&&y>=TOP&&y<H-BOT){
    mark(x,y,c&K_SHIFT_B);drag=1;winput_conf(wd,K_TRACK,1);
   }
  }
 }else if(!(c&K_EVENT)){enddrag();keyword(c,k);}
 redraw_needed=1;
}
int main(argc,argv) int argc;char **argv;{
 struct event_code e[25];int n,i;
 if(argc==4&&!strcmp(argv[1],"-export-rtf"))return load(argv[2])&&savertf(argv[3])?0:1;
 if(argc==2&&!strcmp(argv[1],"-test"))return testword();
 if(argc==2&&!strcmp(argv[1],"-test-extra"))return testextra();
 if(argc==2){if(strlen(argv[1])>=sizeof(path)||!load(argv[1])){fprintf(stderr,"Cannot open %s\n",argv[1]);return 1;}strcpy(path,argv[1]);}
 W=740;H=550;signal(SIGINT,stop);signal(SIGTERM,stop);signal(SIGHUP,stop);
 if(!w9font(W9F_DEFAULT,0)){fprintf(stderr,"HP raster fonts unavailable\n");return 1;}
 if(openwin()<0){perror("W9 Word");closewin();return 1;}wsetlabel(gd,"W9 Word");
 while(alive){n=winput_read(wd,e,25);for(i=0;i<n&&alive;i++)packet(&e[i]);if(redraw_needed&&alive)display();if(alive)w9wait(wd,W9_IDLE,n);}
 closewin();return 0;
}
