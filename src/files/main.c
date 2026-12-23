#include "w9wait.h"
/* W9 Files: native HP-UX 7 / Windows/9000 graphical file manager.
 * Small fixed memory footprint; no X11; no shell commands on filenames.
 * Developed for HP 9000/370 running the original HP Windows/9000.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <dirent.h>
#include <unistd.h>
#include <starbase.c.h>
#include <window.h>
#include "w9reg.h"

#define CW 8
#define CH 16
#define PATHLEN 512
#define MAXENT 320
#define NAMELEN 256
#define ROWH 22
#define LISTY 120
#define MPATH 1
#define MNEW 2
#define MRENAME 3
#define MCOPY 4
#define MDELETE 5

static struct fentry {
    char name[NAMELEN];
    long size;
    time_t when;
    int type; /* 0 file, 1 directory, 2 other */
} entries[MAXENT], tmpentry;
static int nentries, omitted, selected = -1, firstrow, showhidden;
static char current[PATHLEN]="/",homepath[PATHLEN]="/",w9bin[PATHLEN]="/usr/w9desktop/bin";
static char message[180]="Click a directory to select; double-click to enter.";
static char answer[PATHLEN];
static int mode;
static int W=632,H=470,RW,RH,colors,black,white,chrome,accent,light,muted;
static int gd= -1, wd= -1, wmfd= -1, font= -1, alive=1, dirty=1;
static int rgb[256][3];
static int lastindex= -1;
static time_t lastclick;
static int rows_visible() { int n=(H-174)/ROWH; return n>1?n:1; }
static void stop() { alive=0; }

static void rect(x,y,w,h,col)
int x,y,w,h,col;
{
    if(x<0){w+=x;x=0;} if(y<0){h+=y;y=0;}
    if(x+w>W)w=W-x; if(y+h>H)h=H-y;
    if(w<=0||h<=0)return;
    fill_color_index(gd,col); interior_style(gd,INT_SOLID,FALSE);
    dcrectangle(gd,x,y,x+w-1,y+h-1);
}
static void drawtext(x,y,s,n,fg,bg)
int x,y,n,fg,bg; char *s;
{
    if(x<0||x>=W||y<0||y+CH>H)return;
    if(n>(W-x)/CW)n=(W-x)/CW;
    if(n<1)return;
    fm_colors(gd,fg,bg); fm_write(gd,x,y,s,n,FALSE,TRUE);
}
static void str(x,y,s,fg,bg)
int x,y,fg,bg; char *s;
{drawtext(x,y,s,(int)strlen(s),fg,bg);}
static void box(x,y,w,h,col)
int x,y,w,h,col;
{rect(x,y,w,h,black);rect(x+1,y+1,w-2,h-2,col);}
static int between(x,y,l,t,w,h)
int x,y,l,t,w,h;
{return x>=l&&y>=t&&x<l+w&&y<t+h;}
static void putbutton(x,y,w,s)
int x,y,w;char *s;
{
    box(x,y,w,24,chrome);
    str(x+(w-(int)strlen(s)*CW)/2,y+4,s,black,chrome);
}
static void palette()
{
    float map[256][3];int i,j;
    inquire_color_table(gd,0,colors,map);
    for(i=0;i<colors;i++)for(j=0;j<3;j++)
        rgb[i][j]=(int)(map[i][j]*255.0+0.5);
}
static int nearest(v)
unsigned long v;
{
    int r=(v>>16)&255,g=(v>>8)&255,b=v&255,i,dr,dg,db,best=0;
    long d,bd=0x7fffffffL;
    for(i=0;i<colors;i++){
        dr=r-rgb[i][0];dg=g-rgb[i][1];db=b-rgb[i][2];
        d=(long)dr*dr*2+(long)dg*dg*4+(long)db*db;
        if(d<bd){bd=d;best=i;if(!d)break;}
    }
    return best;
}
static int openwin()
{
    char wmname[128],name[40],path[128],driver[40];
    int wx,wy,ix,iy,sw,sh,depth,sfkh,flags;
    if(!getenv("WMDIR")){fprintf(stderr,"WMDIR not set\n");return -1;}
    wmpathmake("WMDIR","wm",wmname);
    if((wmfd=open(wmname,O_RDWR))<0||winit(wmfd))return -1;
    wdfltpos(wmfd,5,&wx,&wy,&ix,&iy,name);
    wmpathmake("WMDIR",name,path);
    wgetscreen(wmfd,&sw,&sh,&depth,&colors,&sfkh);
    RW=sw-32;RH=sh-64;
    if(W>RW)W=RW;if(H>RH)H=RH;
    if(W<400||H<250)return -1;
    wx=(sw-W)/2;wy=(sh-H)/2;
    if(wcreate_graphics(wmfd,path,wx,wy,W,H,RW,RH,FALSE,TRUE))return -1;
    wminquire(wmfd,"WMDRIVER",driver);
    if((gd=gopen(path,OUTDEV,driver,0))<0||winit(gd))return -1;
    wautodestroy(gd,1);wrecover(gd,1);
    mapping_mode(gd,TRUE);clip_indicator(gd,CLIP_TO_RECT);
    if(colors<2)colors=2;if(colors>256)colors=256;
    palette();black=nearest(0x000000L);white=nearest(0xffffffL);
    chrome=nearest(0xddddddL);accent=nearest(0x315d96L);
    light=nearest(0xe9edf4L);muted=nearest(0x888888L);
    if(black==white){black=0;white=1;chrome=1;accent=black;light=white;muted=black;}
    if(chrome==black)chrome=white;
    if(fm_load(gd,"/usr/lib/raster/8x16/lp.8U",&font)<0)return -1;
    wsetecho(gd,3,0,0,FALSE);
    if((wd=open(path,O_RDWR|O_NDELAY))<0||winit(wd)||wgskbd(wd,2)<0)return -1;
    flags=fcntl(wd,F_GETFL,0);
    if(flags<0||fcntl(wd,F_SETFL,flags|O_NDELAY)<0)return -1;
    wtop(gd,TRUE);wselect(gd,TRUE);
    wsetlabel(gd,"W9 Files - Windows/9000 File Manager");
    return 0;
}
static void closewin()
{
    if(wd>=0)close(wd);
    if(gd>=0){if(font>=0)fm_remove(gd,font);wterminate(gd);gclose(gd);}
    if(wmfd>=0)close(wmfd);
}
static int validname(s)
char *s;
{
    int i,n=(int)strlen(s);
    if(!n||n>=NAMELEN||!strcmp(s,".")||!strcmp(s,".."))return 0;
    for(i=0;i<n;i++)if(s[i]=='/'||s[i]=='\n'||s[i]=='\r')return 0;
    return 1;
}
static int join(dest,dir,name)
char *dest,*dir,*name;
{
    int a=(int)strlen(dir),b=(int)strlen(name);
    if(a+b+2>=PATHLEN)return -1;
    strcpy(dest,dir);if(a>1&&dest[a-1]=='/')dest[--a]=0;
    if(a==1&&dest[0]=='/')strcat(dest,name);
    else{strcat(dest,"/");strcat(dest,name);}
    return 0;
}
static int cmpentry(a,b)
struct fentry *a,*b;
{
    int i,x,y;
    if(a->type==1&&b->type!=1)return -1;
    if(a->type!=1&&b->type==1)return 1;
    for(i=0;;i++){
        x=tolower((unsigned char)a->name[i]);
        y=tolower((unsigned char)b->name[i]);
        if(x!=y)return x-y;
        if(!x)return 0;
    }
}
static void say(s)
char *s;
{strncpy(message,s,sizeof(message)-1);message[sizeof(message)-1]=0;dirty=1;}
static int scandirpath(path)
char *path;
{
    DIR *d;struct dirent *de;struct stat st;char full[PATHLEN];
    int pos,j,direrr=0;
    d=opendir(path);
    if(!d){say("Unable to open directory");return -1;}
    nentries=0;omitted=0;
    while((de=readdir(d))!=(struct dirent *)0){
        if(!strcmp(de->d_name,".")||!strcmp(de->d_name,".."))continue;
        if(!showhidden&&de->d_name[0]=='.')continue;
        if(strlen(de->d_name)>=NAMELEN){omitted++;continue;}
        if(join(full,path,de->d_name)<0){omitted++;continue;}
        if(nentries==MAXENT){omitted++;continue;}
        strcpy(tmpentry.name,de->d_name);
        if(lstat(full,&st)<0){tmpentry.type=2;tmpentry.size=0;tmpentry.when=0;}
        else {
            tmpentry.type=((st.st_mode&S_IFMT)==S_IFDIR)?1:
                          ((st.st_mode&S_IFMT)==S_IFREG)?0:2;
            tmpentry.size=(long)st.st_size;tmpentry.when=st.st_mtime;
        }
        pos=nentries;
        while(pos>0&&cmpentry(&tmpentry,&entries[pos-1])<0){
            entries[pos]=entries[pos-1];pos--;
        }
        entries[pos]=tmpentry;nentries++;
    }
    closedir(d);
    return direrr;
}
static void refresh()
{
    selected= -1;firstrow=0;lastindex= -1;
    if(scandirpath(current)==0){
        if(omitted)say("Directory too large: some entries not shown.");
        else say("Ready. Double-click directory; Open, Edit, View for files.");
    }
}
static int navigate(p)
char *p;
{
    struct stat st;char trial[PATHLEN];
    if(!p||!p[0]||p[0]!='/'){say("Enter an absolute directory path");return -1;}
    if(strlen(p)>=PATHLEN){say("Path is too long");return -1;}
    strcpy(trial,p);
    if(stat(trial,&st)<0||(st.st_mode&S_IFMT)!=S_IFDIR){say("Not a directory");return -1;}
    strcpy(current,trial);refresh();return 0;
}
static void parent()
{
    char p[PATHLEN],*q;
    strcpy(p,current);if(strlen(p)>1&&p[strlen(p)-1]=='/')p[strlen(p)-1]=0;
    q=strrchr(p,'/');
    if(!q)return;
    if(q==p)p[1]=0;else *q=0;
    navigate(p);
}
static int selectedpath(out)
char *out;
{
    if(selected<0||selected>=nentries){say("Select a file or folder first");return -1;}
    if(join(out,current,entries[selected].name)<0){say("Path too long");return -1;}
    return 0;
}
static int extmatch(name,ext)
char *name,*ext;
{
    int a=(int)strlen(name),b=(int)strlen(ext),i;
    if(a<b)return 0;
    name+=a-b;
    for(i=0;i<b;i++)if(tolower((unsigned char)name[i])!=ext[i])return 0;
    return 1;
}
static int isimage(name)
char *name;
{return extmatch(name,".gif")||extmatch(name,".jpg")||
        extmatch(name,".jpeg")||extmatch(name,".xbm");}
static int istext(name)
char *name;
{return extmatch(name,".txt")||extmatch(name,".c")||extmatch(name,".h")||
 extmatch(name,".md")||extmatch(name,".log")||extmatch(name,".sh")||
 extmatch(name,".html")||extmatch(name,".htm")||extmatch(name,".conf")||
 extmatch(name,".cfg")||extmatch(name,".ini");}
static void launch(which)
int which;
{
    char full[PATHLEN],exe[PATHLEN],*av[3];int pid;
    if(selectedpath(full)<0)return;
    if(entries[selected].type==1){navigate(full);return;}
    if(entries[selected].type!=0){say("Not a regular file");return;}
    if(which==0)which=isimage(entries[selected].name)?2:
                    extmatch(entries[selected].name,".w9w")?4:extmatch(entries[selected].name,".fig")?3:istext(entries[selected].name)?1:extmatch(entries[selected].name,".w9d")?3:0;
    if(which==0){say("Unknown file type. Use Edit or View button.");return;}
    sprintf(exe,"%s/%s",w9bin,which==1?"w9edit":which==3?"w9draw":which==4?"w9word":"w9view");
    av[0]=exe;av[1]=full;av[2]=0;
    pid=fork();
    if(pid==0){execv(exe,av);_exit(127);}
    if(pid<0)say("Could not start application");
    else if(which==1)say("Launched W9 Edit; close it to return to W9 Files.");
    else if(which==3)say("Launched W9 Draw");else if(which==4)say("Launched W9 Word");else say("Launched W9 View; close it to return to W9 Files.");
}
static void startmode(m)
int m;
{
    mode=m;answer[0]=0;
    if(m==MPATH)strcpy(answer,current);
    else if(m==MRENAME||m==MCOPY){
        if(selected<0){say("Select an item first");mode=0;return;}
        strcpy(answer,entries[selected].name);
        if(m==MCOPY&&strlen(answer)+5<sizeof(answer))strcat(answer,".copy");
    }else if(m==MDELETE){
        if(selected<0){say("Select an item first");mode=0;return;}
    }
    dirty=1;
}
static int copyfile(src,dest)
char *src,*dest;
{
    int in,out,n,w,k,ok=1;char buf[4096];
    in=open(src,O_RDONLY);if(in<0)return -1;
    out=open(dest,O_WRONLY|O_CREAT|O_EXCL,0666);
    if(out<0){close(in);return -1;}
    while((n=read(in,buf,sizeof(buf)))>0){
        for(k=0;k<n;k+=w){
            w=write(out,buf+k,n-k);
            if(w<=0){ok=0;break;}
        }
        if(!ok)break;
    }
    if(n<0)ok=0;
    if(close(out)<0)ok=0;
    close(in);
    if(!ok){unlink(dest);return -1;}
    return 0;
}
static void confirm()
{
    char src[PATHLEN],dest[PATHLEN];struct stat st;int rc;
    if(mode==MPATH){navigate(answer);mode=0;return;}
    if(mode==MNEW){
        if(!validname(answer)||join(dest,current,answer)<0){say("Invalid folder name");return;}
        if(mkdir(dest,0777)<0){say("Create folder failed (exists or no permission)");return;}
        mode=0;refresh();say("Folder created.");return;
    }
    if(selectedpath(src)<0){mode=0;return;}
    if(mode==MDELETE){
        if(strcmp(answer,"YES")){say("Delete cancelled (type YES to confirm)");mode=0;return;}
        rc=entries[selected].type==1?rmdir(src):unlink(src);
        if(rc<0){say("Delete failed (folder must be empty)");mode=0;return;}
        mode=0;refresh();say("Deleted selected item.");return;
    }
    if(!validname(answer)||join(dest,current,answer)<0){say("Invalid destination name");return;}
    if(!strcmp(dest,src)){say("Choose a different name");return;}
    if(lstat(dest,&st)==0){say("Destination exists: will not overwrite");return;}
    if(mode==MRENAME){
        if(rename(src,dest)<0){say("Rename failed");return;}
        mode=0;refresh();say("Renamed item.");return;
    }
    if(mode==MCOPY){
        if(entries[selected].type!=0){say("Copy supports regular files only");return;}
        if(copyfile(src,dest)<0){say("Copy failed: check permissions and space");return;}
        mode=0;refresh();say("File copied.");return;
    }
}
static char *topnames[]={"Up","Home","Reload","Hidden","Open","Edit","View","Quit"};
static char *botnames[]={"Path","New folder","Rename","Copy","Delete","Help"};
static void draw()
{
    int i,y,end,fg,bg,xsize=W-205,xtime=W-121,show,vis;
    char b[160],safe[NAMELEN],*p;struct tm *t;
    rect(0,0,W,H,white);
    if(W<580||H<320){str(12,15,"Enlarge W9 Files window",black,white);return;}
    for(i=0;i<8;i++)putbutton(8+i*70,6,66,topnames[i]);
    for(i=0;i<6;i++)putbutton(8+i*94,36,90,botnames[i]);
    rect(8,69,W-16,25,light);
    p=current;
    if(strlen(p)>(unsigned int)((W-95)/CW))p+=strlen(p)-(W-95)/CW;
    str(13,73,"Path:",black,light);str(61,73,p,black,light);
    sprintf(b,"%d items%s",nentries,omitted?"+":"");
    str(W-320,98,b,black,white);
    str(45,98,"NAME",black,white);
    str(xsize,98,"BYTES",black,white);
    str(xtime,98,"MODIFIED",black,white);
    vis=rows_visible();
    end=firstrow+vis;if(end>nentries)end=nentries;
    for(i=firstrow;i<end;i++){
        int maxc=(xsize-53)/CW,j;
        y=LISTY+(i-firstrow)*ROWH;
        bg=i==selected?accent:((i&1)?light:white);
        fg=i==selected?white:black;
        rect(8,y,W-44,ROWH,bg);
        str(13,y+3,entries[i].type==1?"[D]":
                   entries[i].type==0?"[ ]":"[?]",fg,bg);
        strncpy(safe,entries[i].name,sizeof(safe)-1);
        safe[sizeof(safe)-1]=0;
        for(j=0;safe[j];j++)if((unsigned char)safe[j]<32)safe[j]='?';
        if(maxc<1)maxc=1;if(maxc>NAMELEN-1)maxc=NAMELEN-1;
        safe[maxc]=0;
        str(45,y+3,safe,fg,bg);
        if(entries[i].type==1)str(xsize,y+3,"<DIR>",fg,bg);
        else if(entries[i].type==0){
            sprintf(b,"%ld",entries[i].size);
            str(xsize,y+3,b,fg,bg);
        }
        t=localtime(&entries[i].when);
        if(t){sprintf(b,"%02d/%02d %02d:%02d",t->tm_mday,t->tm_mon+1,t->tm_hour,t->tm_min);
               str(xtime,y+3,b,fg,bg);}
    }
    box(W-32,LISTY,24,24,chrome);str(W-24,LISTY+4,"^",black,chrome);
    box(W-32,H-77,24,24,chrome);str(W-24,H-73,"v",black,chrome);
    if(nentries>vis){
        sprintf(b,"%d-%d/%d",firstrow+1,end,nentries);
        str(W-110,H-46,b,black,white);
    }
    rect(0,H-51,W,1,black);
    if(mode){
        char *prompt=mode==MPATH?"Directory path:":
           mode==MNEW?"New folder name:":mode==MRENAME?"Rename to:":
           mode==MCOPY?"Copy as:":"Delete selected? Type YES:";
        rect(5,H-48,W-10,23,light);
        str(9,H-45,prompt,black,light);
        if(mode!=MDELETE){
            p=answer;
            if(strlen(p)>(unsigned int)((W-170)/CW))p+=strlen(p)-(W-170)/CW;
            str(165,H-45,p,black,light);
        }else str(252,H-45,answer,black,light);
        str(8,H-22,"Enter=confirm  Esc=cancel  Backspace=erase",black,white);
    }else{
        str(8,H-45,message,black,white);
        if(selected>=0){
            sprintf(b,"Selected: %s",entries[selected].name);
            if(strlen(b)>(unsigned int)((W-20)/CW))b[(W-20)/CW]=0;
            str(8,H-22,b,black,white);
        }else str(8,H-22,"Directory double-click; files: Open/Edit/View",black,white);
    }
}
static void toolbar(row,i)
int row,i;
{
    if(row==0){
        switch(i){
            case 0:parent();break;
            case 1:navigate(homepath);break;
            case 2:refresh();break;
            case 3:showhidden=!showhidden;refresh();break;
            case 4:launch(0);break;
            case 5:launch(1);break;
            case 6:launch(2);break;
            case 7:alive=0;break;
        }
    }else{
        switch(i){
            case 0:startmode(MPATH);break;
            case 1:startmode(MNEW);break;
            case 2:startmode(MRENAME);break;
            case 3:startmode(MCOPY);break;
            case 4:startmode(MDELETE);break;
            case 5:say("Select; double-click folder; Open uses file type. No overwrite.");break;
        }
    }
}
static void click(x,y)
int x,y;
{
    int i,vis;
    time_t now;
    if(mode)return;
    if(y>=6&&y<30&&x>=8&&x<8+8*70){
        i=(x-8)/70;if(x<8+i*70+66)toolbar(0,i);dirty=1;return;
    }
    if(y>=36&&y<60&&x>=8&&x<8+6*94){
        i=(x-8)/94;if(x<8+i*94+90)toolbar(1,i);dirty=1;return;
    }
    vis=rows_visible();
    if(x>=W-32&&y>=LISTY&&y<LISTY+24){
        if(firstrow>0)firstrow--;dirty=1;return;
    }
    if(x>=W-32&&y>=H-77&&y<H-53){
        if(firstrow+vis<nentries)firstrow++;dirty=1;return;
    }
    if(x>=8&&x<W-40&&y>=LISTY&&y<LISTY+vis*ROWH){
        i=firstrow+(y-LISTY)/ROWH;if(i>=nentries)return;
        now=time((time_t *)0);
        if(i==lastindex&&now-lastclick<=1){
            selected=i;launch(0);lastindex= -1;
        }else{selected=i;lastindex=i;lastclick=now;}
        dirty=1;
    }
}
static void key(c,k)
int c,k;
{
    int n;
    if(c&K_UP||c&K_SPECIAL)return;
    if(c&K_CONTROL_B&&k>=64&&k<128)k&=31;
    if(mode){
        n=(int)strlen(answer);
        if(k==27){mode=0;say("Cancelled");return;}
        if(k==13){confirm();dirty=1;return;}
        if(k==8||k==127){if(n)answer[n-1]=0;}
        else if(k>=32&&k<127&&n<PATHLEN-2){
            answer[n]=k;answer[n+1]=0;
        }
        dirty=1;return;
    }
    if(k==17){alive=0;return;}
    if(k==8||k==127){parent();return;}
    if(k==13){launch(0);return;}
    if(k=='j'&&selected+1<nentries){
        selected++;if(selected>=firstrow+rows_visible())firstrow++;dirty=1;
    }else if(k=='k'&&selected>0){
        selected--;if(selected<firstrow)firstrow--;dirty=1;
    }else if(k=='u'){parent();dirty=1;}
    else if(k=='r'){refresh();dirty=1;}
    else if(k=='h'){showhidden=!showhidden;refresh();dirty=1;}
}
static void packet(p)
struct event_code *p;
{
    int c=p->control_byte,k=p->data_byte,x,y,w,h,px,py,rw,rh;
    if(c&K_EVENT){
        switch(p->event_byte){
            case K_DESTROY:alive=0;return;
            case K_REPAINT:case K_ICON_EXP:dirty=1;return;
            case K_SIZE_LR_CT:
                if(!wgetcoords(gd,&x,&y,&w,&h,&px,&py,&rw,&rh)
                    &&w>0&&h>0&&w<=RW&&h<=RH){W=w;H=h;dirty=1;}
                return;
            case K_BUTTON:break;
            default:return;
        }
    }
    if(k==K_BUTTON1&&(c&(K_EVENT|K_SPECIAL))){
        if(getenv("WFILES_DEBUG")) {
            fprintf(stderr,"WFILES_BUTTON x=%d y=%d code=%d\n",p->x,p->y,c);
            fflush(stderr);
        }
        if(!(c&K_UP)){wtop(gd,TRUE);wselect(gd,TRUE);click(p->x,p->y);}
    }else if(!(c&K_EVENT))key(c,k);
}
int main(argc,argv)
int argc;char **argv;
{
    struct event_code ev[25];struct timeval tv;int n,i,scanonly=0;char *env;
    env=getenv("HOME");if(env&&*env==47&&strlen(env)<PATHLEN){strcpy(homepath,env);strcpy(current,env);}
    env=getenv("W9BIN");if(env&&*env==47&&strlen(env)<PATHLEN-16)strcpy(w9bin,env);
    signal(SIGINT,stop);signal(SIGTERM,stop);signal(SIGHUP,stop);
    if(argc>1&&!strcmp(argv[1],"--scan")){
        if(argc!=3||argv[2][0]!='/'||strlen(argv[2])>=PATHLEN){
            fprintf(stderr,"usage: wfiles --scan /absolute/directory\n");return 2;
        }
        strcpy(current,argv[2]);scanonly=1;
    }else if(argc>1){
        if(argc!=2||argv[1][0]!='/'||strlen(argv[1])>=PATHLEN){
            fprintf(stderr,"usage: wfiles [/absolute/directory]\n");return 2;
        }
        strcpy(current,argv[1]);
    }
    if(scandirpath(current)<0){fprintf(stderr,"Cannot scan %s\n",current);return 1;}
    if(scanonly){
        printf("%s: %d entries, %d omitted\n",current,nentries,omitted);
        for(i=0;i<nentries&&i<25;i++)printf("%c %9ld %s\n",entries[i].type==1?'D':'F',entries[i].size,entries[i].name);
        return 0;
    }
    if(openwin()<0){perror("W9 Files open window");closewin();return 1;}
    while(alive){
        n=winput_read(wd,ev,25);
        for(i=0;i<n&&alive;i++)packet(&ev[i]);
        if(alive&&dirty){draw();make_picture_current(gd);dirty=0;}
        if(alive)w9wait(wd,W9_IDLE,n);
    }
    closewin();return 0;
}
