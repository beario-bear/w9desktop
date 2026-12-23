#include "w9wait.h"
/* W9 Edit - native HP Windows/9000 plain ASCII editor, HP-UX 7 K&R C.
 * Document and filename input share the reusable TextArea component. */
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <starbase.c.h>
#include <window.h>
#include "w9files.h"
#include <signal.h>
#include "wtextarea.h"
#include "docfile.h"
#include "w9reg.h"
#define CAPACITY (256*1024)
#define CW WTA_CW
#define CH WTA_CH
#define ACT_NEW 1
#define ACT_OPEN 2
#define ACT_SAVE 3
#define ACT_SAVEAS 4
#define ACT_QUIT 5
#define ACT_CUT 6
#define ACT_COPY 7
#define ACT_PASTE 8
#define ACT_ALL 9
#define D_OPEN 1
#define D_SAVE 2
#define D_DIRTY 3
#define D_OVERWRITE 4

static TextArea doc,field;
static W9Files selector;
static struct stat stamp,overstamp;
static int known,alive=1,forced,debug,gd = -1,wmfd = -1,wd = -1,font = -1;
static int W=720,H=500,RW,RH,colors,black,white,chrome;
static int mode,menu,pending,drag,redraw_needed=1;
static int ax=8,ay=33,dx,dy,dw,dh,fx,fy,fw;
static int sbpos = -1,sbmax = -1,sbvis = -1;
static int cliplen;
static char *clipboard;
static char filename[256],savepath[256],notice[100],titlelast[96];
static char *fileitems[]={"New          Ctrl-N","Open...      Ctrl-O","Save         Ctrl-S","Save As...   Ctrl-F","Quit         Ctrl-Q"};
static char *edititems[]={"Cut          Ctrl-X","Copy         Ctrl-C","Paste        Ctrl-V","Select All   Ctrl-A"};
static void redraw(),action(),perform(),confirm(),save_as(),do_save(),request();
static void stop() { forced=1; alive=0; }

static void setnotice(s)
char *s;
{
    strncpy(notice,s,sizeof(notice)-1); notice[sizeof(notice)-1]=0;
    redraw_needed=1;
}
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

static void paint_area(t,x,y)
TextArea *t;
int x,y;
{
    wta_draw(t,gd,x,y,W,H,black,white,t==&field||!mode);
}
static void title()
{
    char s[96],*base;
    base=strrchr(filename,'/'); base=base?base+1:filename;
    sprintf(s,"W9 Edit - %.64s%s",filename[0]?base:"Untitled",doc.dirty?" *":"");
    if(strcmp(s,titlelast)) {
        wsetlabel(gd,s); strcpy(titlelast,s);
    }
}
static void scrollbar()
{
    int max=doc.lines-doc.rows,size;
    if(max<0) max=0;
    if(doc.top==sbpos&&max==sbmax&&doc.rows==sbvis) return;
    sbpos=doc.top; sbmax=max; sbvis=doc.rows;
    if(!max) wscroll_set(gd,SCROLLBAR_V,SCROLLBAR_USERMODE);
    else {
        size=(int)((double)doc.rows*max/(max+doc.rows));
        if(size<1) size=1;
        wscroll_set(gd,SCROLLBAR_V,SCROLLBAR_USERMODE|SCROLLBAR_ARROWS|SCROLLBAR_ELEVATOR|SCROLLBAR_SCALE,
                    doc.top,0,max,size);
    }
}
static void geometry()
{
    ta_view(&doc,(H-ay-28)/CH,(W-16)/CW);
    dw=W-24; if(dw>560) dw=560;
    dh=148; if(dh>H-12) dh=H-12;
    dx=(W-dw)/2; dy=(H-dh)/2;
    fx=dx+12; fy=dy+52; fw=dw-24;
    ta_view(&field,1,(fw-6)/CW);
}
static void dialog_draw()
{
    char *heading;
    if(mode==D_OPEN||mode==D_SAVE){wf_draw(&selector,gd,W,H,black,white,chrome);return;}
    box(dx,dy,dw,dh,chrome);
    rect(dx+1,dy+1,dw-2,24,black);
    heading=mode==D_OPEN?"Open file":mode==D_SAVE?"Save As":mode==D_DIRTY?"Unsaved changes":"Replace existing file?";
    str(dx+8,dy+5,heading,white,black);
    if(mode==D_OPEN||mode==D_SAVE) {
        str(dx+12,dy+32,"Filename:",black,chrome);
        box(fx,fy,fw,22,white);
        paint_area(&field,fx+3,fy+3);
        button(dx+12,dy+88,96,mode==D_OPEN?"Open":"Save");
        button(dx+120,dy+88,96,"Cancel");
    } else if(mode==D_DIRTY) {
        str(dx+12,dy+35,"Save changes before continuing?",black,chrome);
        button(dx+12,dy+75,80,"Save");
        button(dx+100,dy+75,88,"Discard");
        button(dx+196,dy+75,80,"Cancel");
    } else {
        str(dx+12,dy+35,"Replace this file?",black,chrome);
        str(dx+12,dy+54,savepath,black,chrome);
        button(dx+12,dy+84,96,"Replace");
        button(dx+120,dy+84,96,"Cancel");
    }
    if(notice[0]) label(dx+12,dy+dh-20,notice,strlen(notice)<(dw-24)/CW?strlen(notice):(dw-24)/CW,black,chrome);
}
static void draw_menu()
{
    int i,n,x; char **items;
    x=menu==1?4:60; n=menu==1?5:4;
    items=menu==1?fileitems:edititems;
    box(x,25,184,n*22+4,chrome);
    for(i=0;i<n;i++) str(x+6,28+i*22,items[i],black,chrome);
}
static void redraw()
{
    char s[128]; int x;
    if(gd<0) return;
    geometry();
    rect(0,0,W,H,white);
    if(W<300||H<180) { str(8,8,"Enlarge W9 Edit window",black,white); make_picture_current(gd); redraw_needed=0; return; }
    rect(0,0,W,26,chrome);
    rect(0,25,W,1,black);
    str(10,5,"File",menu==1?white:black,menu==1?black:chrome);
    str(70,5,"Edit",menu==2?white:black,menu==2?black:chrome);
    paint_area(&doc,ax,ay);
    rect(0,H-23,W,23,chrome); rect(0,H-23,W,1,black);
    sprintf(s,"Line %d, Col %d",ta_line(&doc,doc.caret)+1,ta_col(&doc,doc.caret)+1);
    str(8,H-19,s,black,chrome);
    if(notice[0]&&!mode&&W>256) label(176,H-19,notice,strlen(notice)<(W-256)/CW?strlen(notice):(W-256)/CW,black,chrome);
    x=W-9*CW-8; str(x,H-19,doc.dirty?"Modified ":"Unchanged",black,chrome);
    if(menu) draw_menu();
    if(mode) dialog_draw();
    title(); scrollbar(); make_picture_current(gd);
    redraw_needed=0;
}
static void clipcopy(t,cut)
TextArea *t;
int cut;
{
    int a=ta_select_start(t),b=ta_select_end(t),n=b-a;
    char *p;
    if(!n) return;
    p=malloc(n);
    if(!p) { setnotice("Clipboard allocation failed"); return; }
    ta_read(t,a,p,n);
    if(clipboard) free(clipboard);
    clipboard=p; cliplen=n;
    if(cut) ta_replace(t,a,b,"",0);
    ta_reveal(t);
}
static void clippaste(t)
TextArea *t;
{
    int i;
    if(!cliplen) return;
    if(t==&field) for(i=0;i<cliplen;i++)
        if((unsigned char)clipboard[i]<32) { setnotice("Filename must be one line"); return; }
    if(ta_insert(t,clipboard,cliplen)<0) setnotice("Text area is full");
    ta_reveal(t);
}
static void field_start(m,s)
int m;
char *s;
{
    ta_clear(&field);
    ta_insert(&field,s,strlen(s)); field.dirty=0;
    ta_all(&field);
    mode=m; menu=0; setnotice("");
    wf_start(&selector,m==D_SAVE,s,"*",sizeof(filename));
}
static void save_as()
{ field_start(D_SAVE,filename); }
static void cancel()
{ mode=menu=pending=drag=0; setnotice(""); }
static void perform(a)
int a;
{
    mode=menu=pending=0; setnotice("");
    if(a==ACT_NEW) {
        ta_clear(&doc); filename[0]=0; known=0;
    } else if(a==ACT_OPEN) field_start(D_OPEN,"");
    else if(a==ACT_QUIT) alive=0;
}
static void request(a)
int a;
{
    if(doc.dirty) {
        pending=a; mode=D_DIRTY; menu=0; setnotice("");
    } else perform(a);
}
static void after_save()
{
    int a=pending;
    mode=menu=pending=0; known=stamp.st_ino!=0;
    setnotice("Saved");
    if(a) perform(a);
}
static void do_save(name,force)
char *name;
int force;
{
    struct stat *expected;
    int r;
    expected=force?&overstamp:known&&!strcmp(name,filename)?&stamp:(struct stat *)0;
    r=df_save(&doc,name,expected,force,&stamp);
    if(r==DF_EXISTS&&!force) {
        if(lstat(name,&overstamp)<0) { setnotice("Cannot inspect existing file"); return; }
        strcpy(savepath,name); mode=D_OVERWRITE; setnotice(""); return;
    }
    if(r!=DF_OK) { setnotice(df_message(r)); pending=0; return; }
    if(name!=filename) strcpy(filename,name); after_save();
}
static void confirm(choice)
int choice;
{
    int n,r,a;
    char name[256];
    if(mode==D_DIRTY) {
        if(choice==2) { a=pending; perform(a); }
        else if(choice==1) {
            if(filename[0]) { mode=0; do_save(filename,0); }
            else save_as();
        } else cancel();
        return;
    }
    if(mode==D_OVERWRITE) {
        if(choice==1) do_save(savepath,1);
        else cancel();
        return;
    }
    if(choice!=1) { cancel(); return; }
    strcpy(name,selector.path);
    if(!*name) { setnotice("Enter a filename"); return; }
    if(mode==D_OPEN) {
        r=df_load(&doc,name,&stamp);
        if(r==DF_OK) { strcpy(filename,name); known=1; mode=0; setnotice("Opened"); }
        else setnotice(df_message(r));
    } else do_save(name,0);
}
static void selectresult(r) int r;{
 if(r<0)cancel();else if(r>0){confirm(1);if(mode==D_OPEN||mode==D_SAVE){strncpy(selector.message,notice,79);selector.message[79]=0;}}
 redraw_needed=1;
}
static void action(a)
int a;
{
    menu=0; setnotice("");
    if(a==ACT_NEW||a==ACT_OPEN||a==ACT_QUIT) request(a);
    else if(a==ACT_SAVE) {
        if(filename[0]) do_save(filename,0);
        else save_as();
    } else if(a==ACT_SAVEAS) save_as();
    else if(a==ACT_CUT) clipcopy(&doc,1);
    else if(a==ACT_COPY) clipcopy(&doc,0);
    else if(a==ACT_PASTE) clippaste(&doc);
    else if(a==ACT_ALL) ta_all(&doc);
}
static void key(c,k)
int c,k;
{
    int special,extend,m=0,a=0,r=0,b;
    TextArea *t=mode==D_OPEN||mode==D_SAVE?&field:&doc;
    char ch;
    if(!wta_decode(c,k,&m,&b,&extend)) return;
    special=m!=0;
    k=b;
    if(mode==D_OPEN||mode==D_SAVE){if(m==WTA_BACKSPACE||m==WTA_DELETE)k=8;else if(m)return;selectresult(wf_key(&selector,k));return;}
    if(!special&&k==27) { if(mode) cancel(); else menu=0; return; }
    if(menu) menu=0;
    if(mode==D_DIRTY) {
        if(!special&&(k==13||k=='s'||k=='S')) confirm(1);
        else if(!special&&(k=='d'||k=='D')) confirm(2);
        else if(!special&&(k=='c'||k=='C')) cancel();
        return;
    }
    if(mode==D_OVERWRITE) {
        if(!special&&(k=='y'||k=='Y')) confirm(1);
        else if(!special&&(k=='n'||k=='N'||k==13)) cancel();
        return;
    }
    if(mode&&(k==13&&!special)) { confirm(1); return; }
    setnotice("");
    if(!special) {
        if(k==8) m=WTA_BACKSPACE;
        else if(k==127) m=WTA_DELETE;
        else if(k==5) m=WTA_END;       /* Ctrl-E */
        else if(k==2) m=WTA_HOME;      /* Ctrl-B */
        else if(k==1) { ta_all(t); return; }
        else if(k==3) { clipcopy(t,0); return; }
        else if(k==24) { clipcopy(t,1); return; }
        else if(k==22) { clippaste(t); return; }
        else if(!mode) {
            if(k==14) a=ACT_NEW; else if(k==15) a=ACT_OPEN;
            else if(k==19) a=extend?ACT_SAVEAS:ACT_SAVE;
            else if(k==6) a=ACT_SAVEAS; else if(k==17) a=ACT_QUIT;
        }
        if(a) { action(a); return; }
    }
    if(m==WTA_BACKSPACE||m==WTA_DELETE) r=ta_delete(t,m);
    else if(m) {
        if(t==&field&&(m==WTA_UP||m==WTA_DOWN||m==WTA_PGUP||m==WTA_PGDN)) return;
        ta_move(t,m,extend); return;
    } else if(!special) {
        if(k==13&&!mode) k=10;
        if((k>=32&&k<=126)||(!mode&&(k==9||k==10))) {
            ch=k; r=ta_insert(t,&ch,1);
        }
    }
    if(r<0) setnotice("Text area is full");
    ta_reveal(t);
}
static void mark(x,y,extend)
int x,y,extend;
{
    int r,col;
    TextArea *t;
    if(drag==2) { t = &field; r=0; col=(x-fx-3+CW/2)/CW; }
    else {
        t = &doc; r=(y-ay)/CH; col=(x-ax+CW/2)/CW;
        if(y<ay) { ta_scroll(t,t->top-1); r=0; }
        if(r>=t->rows) { ta_scroll(t,t->top+1); r=t->rows-1; }
        if(x<ax) { if(t->left>0) t->left--; col=0; }
        if(col>=t->cols) { t->left++; col=t->cols-1; }
    }
    if(col<0) col=0;
    if(col>t->cols) col=t->cols;
    ta_place(t,r,col,extend);
}
static void click(x,y,shift)
int x,y,shift;
{
    int i,l,n;
    if(W<300||H<180) return;
    if(mode==D_OPEN||mode==D_SAVE){selectresult(wf_click(&selector,x,y));return;}
    if(mode) {
        if(mode==D_OPEN||mode==D_SAVE) {
            if(inside(x,y,fx,fy,fw,22)) { drag=2; mark(x,y,shift); }
            else if(inside(x,y,dx+12,dy+88,96,24)) confirm(1);
            else if(inside(x,y,dx+120,dy+88,96,24)) cancel();
        } else if(mode==D_DIRTY) {
            if(inside(x,y,dx+12,dy+75,80,24)) confirm(1);
            else if(inside(x,y,dx+100,dy+75,88,24)) confirm(2);
            else if(inside(x,y,dx+196,dy+75,80,24)) cancel();
        } else {
            if(inside(x,y,dx+12,dy+84,96,24)) confirm(1);
            else if(inside(x,y,dx+120,dy+84,96,24)) cancel();
        }
        return;
    }
    if(y<26) {
        if(x<56) menu=menu==1?0:1;
        else if(x<120) menu=menu==2?0:2;
        else menu=0;
        return;
    }
    if(menu) {
        l=menu==1?4:60; n=menu==1?5:4;
        if(inside(x,y,l,27,184,n*22)) {
            i=(y-27)/22; action(menu==1?i+1:i+6); return;
        }
        menu=0; return;
    }
    if(inside(x,y,ax,ay,doc.cols*CW,doc.rows*CH)) { drag=1; mark(x,y,shift); }
}
static void packet(p)
struct event_code *p;
{
    int c=p->control_byte,k=p->data_byte,x,y,w,h,px,py,rw,rh;
    if(debug) { printf("event %x %d %d %d %d\n",c,k,p->event_byte,p->x,p->y); fflush(stdout); }
    redraw_needed=1;
    if(c&K_EVENT) {
        switch(p->event_byte) {
        case K_DESTROY: forced=1; alive=0; return;
        case K_REPAINT: case K_ICON_EXP: return;
        case K_SIZE_LR_CT:
            if(!wgetcoords(gd,&x,&y,&w,&h,&px,&py,&rw,&rh)&&w>0&&h>0&&w<=RW&&h<=RH) {
                W=w; H=h; geometry(); ta_reveal(&doc); ta_reveal(&field);
            }
            return;
        case K_SB_ARROW: if(!mode&&p->y) ta_scroll(&doc,doc.top+p->y); return;
        case K_ELEV_CT: if(!mode&&p->x==SCROLLBAR_V) ta_scroll(&doc,p->y); return;
        case K_MOUSE_MOVE: if(drag) mark(p->x,p->y,1); return;
        case K_USELECTED: case K_OVERFLOW: drag=0; winput_conf(wd,K_TRACK,0); return;
        case K_BUTTON: break;
        default:return;
        }
    }
    if(k==K_BUTTON1&&(c&(K_EVENT|K_SPECIAL))) {
        if(c&K_UP) {
            if(drag) mark(p->x,p->y,1);
            drag=0; winput_conf(wd,K_TRACK,0);
        } else {
            wtop(gd,TRUE); wselect(gd,TRUE);
            click(p->x,p->y,c&K_SHIFT_B);
            if(drag) winput_conf(wd,K_TRACK,1);
        }
    } else if(!(c&K_EVENT)) key(c,k);
    if(debug) { printf("document bytes %d caret %d anchor %d top %d dirty %d mode %d\n",
        ta_len(&doc),doc.caret,doc.anchor,doc.top,doc.dirty,mode); fflush(stdout); }
}
static int near(rgb)
unsigned long rgb;
{
    float cmap[256][3]; int i,r,g,b,dr,dg,db,best=0;
    long d,min=0x7fffffffL;
    r=(rgb>>16)&255; g=(rgb>>8)&255; b=rgb&255;
    inquire_color_table(gd,0,colors,cmap);
    for(i=0;i<colors;i++) {
        dr = r-(int)(cmap[i][0]*255.0+0.5);
        dg = g-(int)(cmap[i][1]*255.0+0.5);
        db = b-(int)(cmap[i][2]*255.0+0.5);
        d=(long)dr*dr+(long)dg*dg+(long)db*db;
        if(d<min) { min=d; best=i; }
    }
    return best;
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
    if(W<200||H<200) return -1;
    wx=(sw-W)/2; wy=(sh-H)/2;
    if(wcreate_graphics(wmfd,path,wx,wy,W,H,RW,RH,FALSE,TRUE)) return -1;
    wminquire(wmfd,"WMDRIVER",driver);
    if((gd=gopen(path,OUTDEV,driver,0))<0||winit(gd)) return -1;
    wautodestroy(gd,1); wrecover(gd,1);
    mapping_mode(gd,TRUE); clip_indicator(gd,CLIP_TO_RECT);
    if(colors<2) colors=2; if(colors>256) colors=256;
    black=near(0L); white=near(0xffffffL); chrome=near(0xddddddL);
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
static void recover_doc()
{
    char name[256],*home=getenv("HOME");
    struct stat recovered;
    int i,r;
    if(!home||strlen(home)>220) home=".";
    for(i=0;i<100;i++) {
        sprintf(name,"%s/wedit-r%05d%02d",home,(int)getpid()%100000,i);
        r=df_save(&doc,name,(struct stat *)0,0,&recovered);
        if(r==DF_OK) { fprintf(stderr,"Unsaved text recovered to %s\n",name); return; }
        if(r!=DF_EXISTS) break;
    }
    fprintf(stderr,"W9 Edit: forced termination; unable to save recovery file\n");
}
int main(argc,argv)
int argc;
char **argv;
{
    struct event_code packets[25]; struct timeval tv;
    int n,i,r;
    if(argc>1&&!strcmp(argv[1],"-test")) return ta_test();
    if(argc>2||(argc>1&&strlen(argv[1])>255)) { fprintf(stderr,"usage: wedit [filename]\n"); return 1; }
    if(ta_init(&doc,CAPACITY)||ta_init(&field,255)) { fprintf(stderr,"Out of memory\n"); return 1; }
    if(argc>1) {
        r=df_load(&doc,argv[1],&stamp);
        if(r!=DF_OK&&r!=DF_MISSING) { fprintf(stderr,"%s: %s\n",argv[1],df_message(r)); return 1; }
        strcpy(filename,argv[1]); known=r==DF_OK;
    }
    debug=getenv("WEDIT_DEBUG")!=0;
    signal(SIGINT,stop); signal(SIGTERM,stop); signal(SIGHUP,stop);
    if(openwin()<0) { perror("W9 Edit window setup"); closewin(); return 1; }
    redraw();
    while(alive) {
        n=winput_read(wd,packets,25);
        for(i=0;i<n&&alive;i++) packet(&packets[i]);
        if(alive&&redraw_needed) redraw();
        if(alive)w9wait(wd,W9_IDLE,n);
    }
    if(forced&&doc.dirty) recover_doc();
    closewin(); ta_free(&doc); ta_free(&field);
    if(clipboard) free(clipboard);
    return 0;
}
