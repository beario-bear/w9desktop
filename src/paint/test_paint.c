#include <stdio.h>
#include <string.h>
#include "image.h"
#include "paintops.h"
static int same(im,x,y,c) WImage *im;int x,y;unsigned long c;{
 unsigned char *p=im->rgb+3L*((long)y*im->w+x);
 return p[0]==((c>>16)&255)&&p[1]==((c>>8)&255)&&p[2]==(c&255);
}
int main(){
 WImage im,tmp;FILE *f;int i,rc;char msg[100];static char *names[]={"wp-test.gif","wp-test.jpg","wp-test.ppm","wp-test.xbm"};
 memset((char *)&im,0,sizeof(im));memset((char *)&tmp,0,sizeof(tmp));
 if(wi_allocate(&im,64,48,"RGB"))return 1;
 memset((char *)im.rgb,255,64*48*3);
 wp_line(&im,0,0,63,47,0L);if(!same(&im,0,0,0L)||!same(&im,63,47,0L))return 2;
 wp_shape(&im,2,2,3,12,13,0xff0000L);if(!same(&im,2,7,0xff0000L)||!same(&im,4,7,0xffffffL))return 3;
 wp_shape(&im,3,15,3,20,13,0x00ff00L);if(!same(&im,17,5,0x00ff00L))return 4;
 wp_shape(&im,4,24,3,40,17,0x0000ffL);if(!same(&im,32,3,0x0000ffL)||!same(&im,32,10,0xffffffL))return 5;
 wp_shape(&im,5,42,3,60,17,0xff0000L);if(!same(&im,51,10,0xff0000L))return 6;
 wp_text(&im,2,30,"HP-UX",0L);
 for(i=0;i<4;i++){
  f=fopen(names[i],"wb");if(!f)return 7;
  rc=wp_save(f,&im,i);if(fclose(f)||rc)return 8;
  if(wi_open(names[i],&tmp,msg)){printf("%s: %s\n",names[i],msg);return 9;}
  if(tmp.w!=64||tmp.h!=48)return 10;
  if(i==2&&memcmp((char *)im.rgb,(char *)tmp.rgb,64*48*3))return 11;
  printf("%s round trip: %dx%d %s\n",names[i],tmp.w,tmp.h,tmp.format);
  wi_free(&tmp);
 }wi_free(&im);return 0;
}
