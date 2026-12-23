/* Opt-in title registry for W9 Tasks. Include AFTER window.h and
 * ordinary application headers. Replaces subsequent wsetlabel calls.
 * All failures are non-fatal: the native label still works normally.
 */
#ifndef W9REG_H
#define W9REG_H
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <ctype.h>
extern char *getenv();
static int w9_label(fd,title) int fd;char *title;{
 int result,i,out;long pid;char name[128],*base,*home,d[224],p[256],tmp[256],native[128];
 struct stat st,dev;FILE *f;
 result=wsetlabel(fd,title);
 if(result<0)return result;
 home=getenv("HOME");if(!home||*home!='/'||strlen(home)>180)return result;
 /* wgetname returns the window device pathname, not the border label. */
 name[0]=0;if(wgetname(fd,name)<0||!*name)return result;
 base=strrchr(name,'/');base=base?base+1:name;
 if(!*base||strlen(base)>30)return result;
 for(i=0;base[i];i++)if(!isalnum((unsigned char)base[i])&&base[i]!='_'&&base[i]!='-'&&base[i]!='.')return result;
 wmpathmake("WMDIR",base,native);
 if(stat(native,&dev)<0||!S_ISCHR(dev.st_mode))return result;
 sprintf(d,"%s/.w9tasks",home);
 if(lstat(d,&st)<0){if(mkdir(d,0700)<0||lstat(d,&st)<0)return result;}
 if(!S_ISDIR(st.st_mode)||st.st_uid!=getuid()||(st.st_mode&077)!=0)return result;
 sprintf(p,"%s/%s",d,base);pid=(long)getpid();sprintf(tmp,"%s/.t%ld",d,pid);
 out=open(tmp,O_WRONLY|O_CREAT|O_EXCL,0600);if(out<0)return result;
 f=fdopen(out,"w");if(!f){close(out);unlink(tmp);return result;}
 fprintf(f,"%ld %lu %lu\n",pid,(unsigned long)dev.st_ino,(unsigned long)dev.st_rdev);
 for(i=0;title[i]&&i<64;i++)fputc(isprint((unsigned char)title[i])?title[i]:'?',f);
 fputc('\n',f);
 if(fclose(f)==0)rename(tmp,p);
 unlink(tmp);return result;
}
#define wsetlabel w9_label
#endif
