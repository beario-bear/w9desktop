/* Integer geometry and clipping tests, no Windows/9000 dependency. */
#include <stdio.h>
#include <string.h>
#include "clockface.h"
static unsigned char p[40002];
static int test(w,h)
int w,h;
{
    Canvas c; ClockColors col;
    int x,y,err=0,i;
    p[0]=77; p[w*h+1]=88;
    col.bg=1; col.face=2; col.ink=3; col.hour=4; col.minute=5; col.second=6;
    cf_init(&c,p+1,w,h); cf_face(&c,&col);
    if(p[1]!=col.bg&&w>10&&h>10) err++;
    cf_point(&c,0,10,&x,&y); if(x!=c.cx||y!=c.cy-10) err++;
    cf_point(&c,900,10,&x,&y); if(x!=c.cx+10||y!=c.cy) err++;
    cf_point(&c,1800,10,&x,&y); if(x!=c.cx||y!=c.cy+10) err++;
    cf_point(&c,2700,10,&x,&y); if(x!=c.cx-10||y!=c.cy) err++;
    for(i=0;i<60;i++) {
        cf_init(&c,p+1,w,h); cf_hands(&c,&col,3,15,i);
        if(c.left<0||c.top<0||c.right>=w||c.bottom>=h) err++;
        if(p[0]!=77||p[w*h+1]!=88) err++;
    }
    return err;
}
int main()
{
    int err=test(200,200)+test(100,167)+test(167,100)+test(15,13)+test(1,1);
    printf("Clock face tests: %s (%d errors)\n",err?"FAIL":"PASS",err);
    return err!=0;
}
