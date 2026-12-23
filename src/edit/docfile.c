/* Unix plain-text file I/O; atomic replacement in the same directory.
 * Source bytes, including tabs and CR/LF, are preserved. */
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <errno.h>
#include "docfile.h"
#ifdef __STDC__
#include <stdlib.h>
#include <unistd.h>
#else
extern char *malloc();
extern void free();
#endif
static int same(a,b)
struct stat *a,*b;
{
    return a->st_dev==b->st_dev&&a->st_ino==b->st_ino&&
        a->st_size==b->st_size&&a->st_mtime==b->st_mtime&&a->st_ctime==b->st_ctime;
}
static int regular(s)
struct stat *s;
{ return (s->st_mode&S_IFMT)==S_IFREG; }
char *df_message(code)
int code;
{
    switch(code) {
    case DF_OK:return "OK";
    case DF_BADTEXT:return "Not an ASCII text file";
    case DF_TOOLARGE:return "File exceeds editor capacity";
    case DF_EXISTS:return "File already exists";
    case DF_CHANGED:return "File changed on disk; use Save As";
    case DF_UNSAFE:return "Not a regular, safe to replace file";
    case DF_MISSING:return "File does not exist";
    default:return "File access or I/O error";
    }
}
int df_load(t,name,stamp)
TextArea *t;
char *name;
struct stat *stamp;
{
    char *buf; int fd,n,total=0,i,c,result=DF_OK,req;
    struct stat st,after;
    if(lstat(name,&st)<0) return errno==ENOENT?DF_MISSING:DF_IO;
    if(!regular(&st)) return DF_UNSAFE;
    if(st.st_size>t->capacity) return DF_TOOLARGE;
    fd=open(name,O_RDONLY);
    if(fd<0) return DF_IO;
    if(fstat(fd,&after)<0||!same(&st,&after)) { close(fd); return DF_CHANGED; }
    buf=malloc(t->capacity+1);
    if(!buf) { close(fd); return DF_IO; }
    while(total<=t->capacity) {
        req=t->capacity+1-total; if(req>4096) req=4096;
        n=read(fd,buf+total,req);
        if(n<0) { if(errno==EINTR) continue; result=DF_IO; break; }
        if(!n) break;
        total+=n;
    }
    if(result==DF_OK&&total>t->capacity) result=DF_TOOLARGE;
    if(result==DF_OK&&(fstat(fd,&after)<0||!same(&st,&after))) result=DF_CHANGED;
    if(close(fd)<0&&result==DF_OK) result=DF_IO;
    if(result==DF_OK) {
        for(i=0;i<total;i++) {
            c=(unsigned char)buf[i];
            if(c!=9&&c!=10&&c!=13&&(c<32||c>126)) { result=DF_BADTEXT; break; }
        }
    }
    if(result==DF_OK) {
        if(ta_replace(t,0,ta_len(t),buf,total)<0) result=DF_IO;
        else {
            t->caret=t->anchor=t->top=t->left=t->dirty=0; t->goal = -1; *stamp=after;
        }
    }
    free(buf); return result;
}
/* expected is the loaded/saved version (NULL for a new filename).
 * replace=1 is used ONLY after the user explicitly confirms Save As.
 * A newly appeared/changed file is checked again immediately before rename. */
int df_save(t,name,expected,replace,stamp)
TextArea *t;
char *name;
struct stat *expected,*stamp;
int replace;
{
    struct stat old,now;
    char tmp[512],buf[4096],*slash;
    int exists,fd = -1,i,dir,n,j,k,offset,result=DF_IO;
    if(!name[0]||strlen(name)>255) return DF_IO;
    exists=lstat(name,&old)==0;
    if(!exists&&errno!=ENOENT) return DF_IO;
    if(expected&&(!exists||!same(expected,&old))) return DF_CHANGED;
    if(exists) {
        if(!regular(&old)||old.st_nlink!=1||old.st_uid!=getuid()||access(name,2)<0) return DF_UNSAFE;
        if(!expected&&!replace) return DF_EXISTS;
    }
    slash=strrchr(name,'/'); dir=slash?(slash-name)+1:0;
    if(dir) memcpy(tmp,name,dir);
    for(i=0;i<100;i++) {
        sprintf(tmp+dir,".we%05d%02d",(int)getpid()%100000,i);
        fd=open(tmp,O_WRONLY|O_CREAT|O_EXCL,0600);
        if(fd>=0) break;
        if(errno!=EEXIST) return DF_IO;
    }
    if(fd<0) return DF_IO;
    offset=0;
    while(offset<ta_len(t)) {
        n=ta_read(t,offset,buf,sizeof(buf));
        if(n<=0) goto fail;
        for(j=0;j<n;j+=k) {
            k=write(fd,buf+j,n-j);
            if(k<0&&errno==EINTR) { k=0; continue; }
            if(k<=0) goto fail;
        }
        offset+=n;
    }
    if(fsync(fd)<0) goto fail;
    if(close(fd)<0) { fd = -1; goto fail; }
    fd = -1;
    if(exists&&chmod(tmp,old.st_mode&0777)<0) goto fail;
    if(exists) {
        if(lstat(name,&now)<0||!same(&old,&now)) { result=DF_CHANGED; goto fail; }
    } else if(lstat(name,&now)==0) { result=DF_EXISTS; goto fail; }
    else if(errno!=ENOENT) goto fail;
    if(rename(tmp,name)<0) goto fail;
    /* The rename committed the data even if a following stat fails. */
    memset((char *)stamp,0,sizeof(*stamp));
    lstat(name,stamp);
    t->dirty=0;
    return DF_OK;
fail:
    if(fd>=0) close(fd);
    unlink(tmp);
    return result;
}
