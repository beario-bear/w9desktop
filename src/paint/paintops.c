/* Display-independent operations on packed RGB. */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include "image.h"
#include "glyphs.h"
#include "w9font.h"
void wp_dot(im,x,y,c)
WImage *im; int x,y; unsigned long c;
{
 unsigned char *p;
 if(!im->rgb||x<0||y<0||x>=im->w||y>=im->h)return;
 p=im->rgb+3L*((long)y*im->w+x);p[0]=c>>16;p[1]=c>>8;p[2]=c;
}
void wp_line(im,x,y,u,v,c)
WImage *im; int x,y,u,v; unsigned long c;
{
 int dx=abs(u-x),dy= -abs(v-y),sx=x<u?1:-1,sy=y<v?1:-1,e=dx+dy,t;
 for(;;){wp_dot(im,x,y,c);if(x==u&&y==v)break;t=2*e;if(t>=dy){e+=dy;x+=sx;}if(t<=dx){e+=dx;y+=sy;}}
}
void wp_shape(im,tool,x,y,u,v,c)
WImage *im;int tool,x,y,u,v;unsigned long c;
{
 int i,j,t,l,r;double a,b,cx,cy,z;
 if(tool==1){wp_line(im,x,y,u,v,c);return;}
 if(x>u){t=x;x=u;u=t;}if(y>v){t=y;y=v;v=t;}
 if(tool==2){wp_line(im,x,y,u,y,c);wp_line(im,x,v,u,v,c);wp_line(im,x,y,x,v,c);wp_line(im,u,y,u,v,c);return;}
 if(tool==3){for(j=y;j<=v;j++)wp_line(im,x,j,u,j,c);return;}
 if(x==u||y==v){wp_line(im,x,y,u,v,c);return;}
 a=(u-x)/2.0;b=(v-y)/2.0;cx=(u+x)/2.0;cy=(v+y)/2.0;
 for(j=y;j<=v;j++){z=(j-cy)/b;z=a*sqrt(1.0-z*z);l=(int)(cx-z+0.5);r=(int)(cx+z+0.5);
  if(tool==5)wp_line(im,l,j,r,j,c);else{wp_dot(im,l,j,c);wp_dot(im,r,j,c);}}
 if(tool==4)for(i=x;i<=u;i++){z=(i-cx)/a;z=b*sqrt(1.0-z*z);wp_dot(im,i,(int)(cy-z+0.5),c);wp_dot(im,i,(int)(cy+z+0.5),c);}
}
void wp_text(im,x,y,s,c)
WImage *im;int x,y;char *s;unsigned long c;
{
 int i,j,k;for(;*s;s++,x+=8){k=(unsigned char)*s;if(k<32||k>126)k='?';
 for(j=0;j<14;j++)for(i=0;i<8;i++)if(glyphs[k-32][j]&(1<<i))wp_dot(im,x+i,y+j,c);}
}

void wp_text_size(im,x,y,s,c,size)
WImage *im;int x,y,size;char *s;unsigned long c;
{
 W9Font *f=w9font(size,0);int i,j;
 if(!f){wp_text(im,x,y,s,c);return;}
 for(;*s;s++,x+=f->w)for(j=0;j<f->h;j++)for(i=0;i<f->w;i++)if(w9fbit(f,(unsigned char)*s,i,j))wp_dot(im,x+i,y+j,c);
}
