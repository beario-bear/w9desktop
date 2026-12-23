#define WF_TEST
#include "w9files.h"
static W9Files f;
int main(){
 char dir[WF_MAX],path[WF_MAX];FILE *out;
 sprintf(dir,"/tmp/w9sel.%ld",(long)getpid());
 if(mkdir(dir,0700))return 1;
 wf_join(dir,"alpha.txt",path,WF_MAX);out=fopen(path,"w");if(!out)return 1;fputs("ok",out);fclose(out);
 wf_start(&f,0,path,"*.txt",WF_MAX);
 if(f.nf!=1||strcmp(f.files[0],"alpha.txt")||wf_accept(&f)!=1||strcmp(f.path,path))return 2;
 wf_key(&f,21);wf_key(&f,'x');if(wf_accept(&f)!=0)return 3;
 wf_key(&f,27);wf_start(&f,1,path,"*",WF_MAX);
 wf_key(&f,21);strcpy(f.name,"new.txt");if(wf_accept(&f)!=1)return 4;
 strcpy(f.name,"new-filename-1234567.txt");if(wf_accept(&f)!=1)return 6;
 strcpy(f.name,"alpha.txt.more-than-14");if(wf_accept(&f)!=1)return 7;
 out=fopen(f.path,"w");if(!out)return 8;fputs("long",out);fclose(out);
 if(!wf_directory(&f,"..")||strcmp(f.dir,"/tmp"))return 5;
 unlink(f.path);unlink(path);rmdir(dir);
 puts("File selector: scan, wildcards, path, open/save, long names and parent navigation PASS");return 0;
}
