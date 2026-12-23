/* Headless decoder smoke test; expected dimensions supplied by caller. */
#include <stdio.h>
#include <string.h>
#include "image.h"
int main(argc,argv)
int argc;
char **argv;
{
    WImage im;
    char msg[100];
    unsigned long hash;
    long i;
    int j,err=0;
    memset((char *)&im,0,sizeof(im));
    for(j=1;j<argc;j++) {
        if(wi_open(argv[j],&im,msg)) { fprintf(stderr,"%s: %s\n",argv[j],msg); err=1; continue; }
        hash=(unsigned long)0x811c9dc5L;
        for(i=0;i<(long)im.w*im.h*3L;i++) hash=((hash^im.rgb[i])*16777619L)&0xffffffffL;
        printf("%s %s %dx%d RGB %08lx\n",argv[j],im.format,im.w,im.h,hash);
    }
    wi_free(&im); return err;
}
