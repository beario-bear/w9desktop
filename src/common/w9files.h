/* Shared native Windows/9000 file selector. K&R / C89.
 * One state per application; calls return 0 (continue), 1 (accept), -1 (cancel).
 * Include after window.h. Application owns file I/O, overwrite and dirty checks.
 */
#ifndef W9FILES_H
#define W9FILES_H
#include <sys/types.h>
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define WF_MAX 256
#define WF_COUNT 512
typedef struct {
 char dir[WF_MAX],name[WF_MAX],filter[WF_MAX],path[WF_MAX],message[80];
 char dirs[WF_COUNT][WF_MAX],files[WF_COUNT][WF_MAX];
 int nd,nf,dt,ft,focus,save,limit,replace,extra,choice;
 int x,y,w,h,rows;
} W9Files;
static int wf_min(a,b) int a,b; {return a<b?a:b;}
static int wf_max(a,b) int a,b; {return a>b?a:b;}
static int wf_cmp(a,b) const void *a,*b; {return strcmp((const char *)a,(const char *)b);}
static int wf_match(p,s) char *p,*s; {
 while(*p){if(*p=='*'){while(*p=='*')p++;if(!*p)return 1;do{if(wf_match(p,s))return 1;}while(*s++);return 0;}
 if(!*s||(*p!='?'&&*p!=*s))return 0;p++;s++;}return !*s;
}
static int wf_join(d,n,p,limit) char *d,*n,*p;int limit; {
 int l=strlen(d);
 if(*n=='/'){if(strlen(n)>=limit)return 0;strcpy(p,n);return 1;}
 if(l+strlen(n)+2>limit)return 0;
 strcpy(p,d);if(l&&d[l-1]!='/')strcat(p,"/");strcat(p,n);return 1;
}
/* Normalize absolute paths lexically; never change process cwd. */
static void wf_normal(p) char *p; {
 char b[WF_MAX],*q,*n;int used=1,len;
 if(*p!='/')return;
 b[0]='/';b[1]=0;q=p;
 while(*q){while(*q=='/')q++;n=q;while(*q&&*q!='/')q++;len=q-n;
 if(!len||(len==1&&*n=='.'))continue;
 if(len==2&&n[0]=='.'&&n[1]=='.'){while(used>1&&b[used-1]!='/')used--;if(used>1)used--;b[used]=0;continue;}
 if(used>1)b[used++]='/';memcpy(b+used,n,len);used+=len;b[used]=0;
 }strcpy(p,b);
}
static int wf_scan(f) W9Files *f; {
 DIR *d;struct dirent *e;struct stat st;char p[WF_MAX];int overflow=0;
 d=opendir(f->dir);if(!d){strcpy(f->message,"Cannot read directory");return 0;}
 f->nd=1;strcpy(f->dirs[0],"..");f->nf=f->dt=f->ft=0;
 while((e=readdir(d))!=0){if(!strcmp(e->d_name,".")||!strcmp(e->d_name,".."))continue;
 if(!wf_join(f->dir,e->d_name,p,WF_MAX)||stat(p,&st)<0)continue;
 if(S_ISDIR(st.st_mode)){if(f->nd<WF_COUNT)strcpy(f->dirs[f->nd++],e->d_name);else overflow=1;}
 else if(S_ISREG(st.st_mode)&&wf_match(f->filter,e->d_name)){if(f->nf<WF_COUNT)strcpy(f->files[f->nf++],e->d_name);else overflow=1;}
 }
 closedir(d);qsort(f->dirs+1,f->nd-1,WF_MAX,wf_cmp);qsort(f->files,f->nf,WF_MAX,wf_cmp);
 strcpy(f->message,overflow?"List limit reached; narrow filter":"");return 1;
}
static int wf_directory(f,n) W9Files *f;char *n; {
 char p[WF_MAX],old[WF_MAX];if(!wf_join(f->dir,n,p,WF_MAX)){strcpy(f->message,"Path too long");return 0;}
 /* Keep symlink semantics for directory navigation; only collapse .. via real path
  * where possible. Here lexical parent is intentional, like a file browser. */
 wf_normal(p);strcpy(old,f->dir);strcpy(f->dir,p);
 if(!wf_scan(f)){strcpy(f->dir,old);return 0;}
 f->name[0]=0;f->focus=0;f->replace=0;return 1;
}
static void wf_start(f,save,initial,pattern,limit) W9Files *f;int save,limit;char *initial,*pattern; {
 char p[WF_MAX],*s;f->save=save;f->limit=wf_min(limit,WF_MAX);
 f->extra=0;f->choice=0;f->rows=0;f->name[0]=0;f->focus=0;f->replace=1;
 if(!getcwd(f->dir,WF_MAX))strcpy(f->dir,"/");
 strncpy(f->filter,pattern,WF_MAX-1);f->filter[WF_MAX-1]=0;
 if(*initial&&wf_join(f->dir,initial,p,WF_MAX)){
 s=strrchr(p,'/');if(s){strcpy(f->name,s+1);if(s==p)s[1]=0;else *s=0;strcpy(f->dir,p);}
 }
 f->nd=f->nf=0;if(!wf_scan(f)){if(!getcwd(f->dir,WF_MAX))strcpy(f->dir,"/");wf_scan(f);}
}
static int wf_accept(f) W9Files *f; {
 struct stat st;
 if(!*f->name){strcpy(f->message,"Enter or select a filename");return 0;}
 if(!wf_join(f->dir,f->name,f->path,f->limit)){strcpy(f->message,"Path too long");return 0;}
 if(stat(f->path,&st)==0){if(S_ISDIR(st.st_mode)){wf_directory(f,f->path);return 0;}
 if(!S_ISREG(st.st_mode)){strcpy(f->message,"Not a regular file");return 0;}}
 else if(!f->save){strcpy(f->message,"File not found");return 0;}
 return 1;
}
static int wf_key(f,k) W9Files *f;int k; {
 char *p;int n;
 if(k==27)return -1;
 if(k==9){f->focus=!f->focus;f->replace=0;return 0;}
 if(k==13||k==10){if(f->focus){if(!*f->filter)strcpy(f->filter,"*");wf_scan(f);return 0;}return wf_accept(f);}
 p=f->focus?f->filter:f->name;n=strlen(p);
 if(k==21||k==1){if(k==21)p[0]=0;else f->replace=1;return 0;}
 if(k==8||k==127){if(f->replace)p[0]=0;else if(n)p[n-1]=0;f->replace=0;}
 else if(k>=32&&k<127){if(f->replace){n=0;f->replace=0;}if(n<WF_MAX-1){p[n]=k;p[n+1]=0;}}
 return 0;
}
#ifndef WF_TEST
static void wf_rect(g,x,y,w,h,c) int g,x,y,w,h,c; {
 if(w<1||h<1)return;fill_color_index(g,c);interior_style(g,INT_SOLID,FALSE);dcrectangle(g,x,y,x+w-1,y+h-1);
}
static void wf_box(g,x,y,w,h,b,c) int g,x,y,w,h,b,c; {
 wf_rect(g,x,y,w,h,b);wf_rect(g,x+1,y+1,w-2,h-2,c);
}
static void wf_text(g,x,y,w,s,fg,bg) int g,x,y,w,fg,bg;char *s; {
 int n=wf_min(strlen(s),w/8);if(n>0){fm_colors(g,fg,bg);fm_write(g,x,y,s,n,FALSE,TRUE);}
}
static void wf_button(g,x,y,w,s,b,c) int g,x,y,w,b,c;char *s; {
 wf_box(g,x,y,w,22,b,c);wf_text(g,x+4,y+3,w-8,s,b,c);
}
static void wf_draw(f,g,W,H,b,w,c) W9Files *f;int g,W,H,b,w,c; {
 int x,y,a,l,r,i,j,yy,base,fw;char buf[WF_MAX+16],*s;
 if(W<400||H<240){f->rows=0;wf_text(g,8,8,W-16,"Enlarge window for file selector (Esc cancels)",b,c);return;}
 f->w=wf_min(W-12,660);f->h=wf_min(H-12,430);f->x=x=(W-f->w)/2;f->y=y=(H-f->h)/2;
 a=f->w;l=(a-30)/2;r=a-30-l;f->rows=wf_max(1,(f->h-178-(f->extra?26:0))/18);
 wf_box(g,x,y,a,f->h,b,c);wf_rect(g,x+1,y+1,a-2,24,b);
 wf_text(g,x+8,y+4,a-16,f->save?"Save As":"Open file",w,b);
 s=f->dir;fw=(a-16)/8;if(strlen(s)>fw)s+=strlen(s)-fw;wf_text(g,x+8,y+29,a-16,s,b,c);
 wf_text(g,x+8,y+49,64,"Filter:",b,c);wf_box(g,x+72,y+46,a-158,22,b,w);
 sprintf(buf,"%s%s",f->filter,f->focus?"_":"");wf_text(g,x+76,y+49,a-166,buf,b,w);wf_button(g,x+a-80,y+46,72,"Apply",b,c);
 wf_text(g,x+8,y+72,l,"Directories",b,c);wf_text(g,x+18+l,y+72,r,"Files",b,c);
 yy=y+90;wf_box(g,x+8,yy,l,f->rows*18+2,b,w);wf_box(g,x+18+l,yy,r,f->rows*18+2,b,w);
 for(i=0;i<f->rows;i++){j=f->dt+i;if(j<f->nd)wf_text(g,x+12,yy+2+i*18,l-8,f->dirs[j],b,w);
 j=f->ft+i;if(j<f->nf){int selected=!strcmp(f->files[j],f->name);if(selected)wf_rect(g,x+19+l,yy+1+i*18,r-2,18,b);wf_text(g,x+22+l,yy+2+i*18,r-8,f->files[j],selected?w:b,selected?b:w);}}
 yy+=f->rows*18+3;
 wf_button(g,x+8,yy,56,"Prev",b,c);wf_button(g,x+66,yy,56,"Next",b,c);
 wf_button(g,x+18+l,yy,56,"Prev",b,c);wf_button(g,x+76+l,yy,56,"Next",b,c);
 yy+=25;wf_text(g,x+8,yy+3,80,"Filename:",b,c);wf_box(g,x+88,yy,a-96,22,b,w);
 s=f->name;fw=(a-104)/8;if(strlen(s)>=fw)s+=strlen(s)-fw+1;sprintf(buf,"%s%s",s,f->focus?"":"_");
 wf_text(g,x+92,yy+3,a-104,buf,b,w);
 yy+=25;
 if(f->extra){char *formats[4];formats[0]="GIF";formats[1]="JPEG";formats[2]="PPM";formats[3]="XBM";
 for(i=0;i<4;i++)wf_button(g,x+8+68*i,yy,64,formats[i],i==f->choice?w:b,i==f->choice?b:c);yy+=26;}
 wf_button(g,x+8,yy,76,f->save?"Save":"Open",b,c);wf_button(g,x+90,yy,76,"Cancel",b,c);
 wf_text(g,x+174,yy+3,a-182,f->message,b,c);
}
static int wf_click(f,x,y) W9Files *f;int x,y; {
 int l,r,row,yy,a;if(!f->rows)return 0;x-=f->x;y-=f->y;a=f->w;l=(a-30)/2;r=a-30-l;
 if(y>=46&&y<68){if(x>=a-80){if(!*f->filter)strcpy(f->filter,"*");wf_scan(f);return 0;}if(x>=72){f->focus=1;f->replace=0;}return 0;}
 if(y>=90&&y<90+f->rows*18){row=(y-90)/18;
 if(x>=8&&x<8+l&&row+f->dt<f->nd)wf_directory(f,f->dirs[row+f->dt]);
 else if(x>=18+l&&x<a-8&&row+f->ft<f->nf){strcpy(f->name,f->files[row+f->ft]);f->focus=0;f->replace=0;}return 0;}
 yy=93+f->rows*18;
 if(y>=yy&&y<yy+22){if(x>=8&&x<64)f->dt=wf_max(0,f->dt-f->rows);else if(x>=66&&x<122)f->dt=wf_min(wf_max(0,f->nd-f->rows),f->dt+f->rows);
 else if(x>=18+l&&x<74+l)f->ft=wf_max(0,f->ft-f->rows);else if(x>=76+l&&x<132+l)f->ft=wf_min(wf_max(0,f->nf-f->rows),f->ft+f->rows);return 0;}
 yy+=25;if(y>=yy&&y<yy+22){f->focus=0;f->replace=0;return 0;}yy+=25;
 if(f->extra){if(y>=yy&&y<yy+22&&x>=8&&x<280){f->choice=(x-8)/68;return 0;}yy+=26;}
 if(y>=yy&&y<yy+22){if(x>=8&&x<84)return wf_accept(f);if(x>=90&&x<166)return -1;}return 0;
}
#endif
#endif
