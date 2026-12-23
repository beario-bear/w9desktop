/* GIF, JPEG, PPM and XBM exporters. */
#include <stdio.h>
#include <string.h>
#include <setjmp.h>
#include "jpeglib.h"
#include "image.h"
struct pe {struct jpeg_error_mgr pub;jmp_buf jump;};
static void fail(c) j_common_ptr c; {longjmp(((struct pe *)c->err)->jump,1);}
static int jpg(f,im) FILE *f;WImage *im;{
 static struct jpeg_compress_struct c;static struct pe e;JSAMPROW row[1];
 memset((char *)&c,0,sizeof(c));c.err=jpeg_std_error(&e.pub);e.pub.error_exit=fail;
 if(setjmp(e.jump)){jpeg_destroy_compress(&c);return -1;}
 jpeg_create_compress(&c);jpeg_stdio_dest(&c,f);c.image_width=im->w;c.image_height=im->h;
 c.input_components=3;c.in_color_space=JCS_RGB;jpeg_set_defaults(&c);jpeg_set_quality(&c,90,TRUE);
 jpeg_start_compress(&c,TRUE);while(c.next_scanline<c.image_height){row[0]=im->rgb+3L*c.next_scanline*im->w;jpeg_write_scanlines(&c,row,1);}
 jpeg_finish_compress(&c);jpeg_destroy_compress(&c);return 0;
}
static void word(f,n) FILE *f;int n;{putc(n&255,f);putc((n>>8)&255,f);}
static unsigned char block[255];static int bn,nb;static unsigned long bits;
static void byte(f,n) FILE *f;int n;{block[bn++]=n;if(bn==255){putc(bn,f);fwrite((char *)block,1,bn,f);bn=0;}}
static void code(f,n) FILE *f;int n;{bits|=(unsigned long)n<<nb;nb+=9;while(nb>=8){byte(f,(int)(bits&255));bits>>=8;nb-=8;}}
/* 3:3:2 quantization, literal LZW codes with periodic clear before
 * the dictionary reaches 512 entries. Simple, bounded memory. */
static int gif(f,im) FILE *f;WImage *im;{
 long n=(long)im->w*im->h,i;int j,k;unsigned char *p=im->rgb;
 fwrite("GIF87a",1,6,f);word(f,im->w);word(f,im->h);putc(0xf7,f);putc(0,f);putc(0,f);
 for(j=0;j<256;j++){putc(((j>>5)&7)*255/7,f);putc(((j>>2)&7)*255/7,f);putc((j&3)*255/3,f);}
 putc(',',f);word(f,0);word(f,0);word(f,im->w);word(f,im->h);putc(0,f);putc(8,f);
 bn=nb=0;bits=0;code(f,256);k=0;
 for(i=0;i<n;i++,p+=3){if(k==240){code(f,256);k=0;}code(f,((p[0]>>5)<<5)|((p[1]>>5)<<2)|(p[2]>>6));k++;}
 code(f,257);if(nb)byte(f,(int)(bits&255));if(bn){putc(bn,f);fwrite((char *)block,1,bn,f);}putc(0,f);putc(';',f);return 0;
}
static int xbm(f,im) FILE *f;WImage *im;{
 int x,y,k,n,count=0;unsigned char *p;
 fprintf(f,"#define image_width %d\n#define image_height %d\nstatic unsigned char image_bits[] = {\n",im->w,im->h);
 for(y=0;y<im->h;y++)for(x=0;x<im->w;x+=8){n=0;for(k=0;k<8&&x+k<im->w;k++){p=im->rgb+3L*((long)y*im->w+x+k);if(30*p[0]+59*p[1]+11*p[2]<12800)n|=1<<k;}
 if(count++)fprintf(f,",");if(count%12==1)fprintf(f,"\n");fprintf(f,"0x%02x",n);}
 fprintf(f,"\n};\n");return 0;
}
int wp_save(f,im,fmt) FILE *f; WImage *im;int fmt;{
 long n=(long)im->w*im->h*3;int r=0;
 if(fmt==0)r=gif(f,im);else if(fmt==1)r=jpg(f,im);else if(fmt==2){fprintf(f,"P6\n%d %d\n255\n",im->w,im->h);if(fwrite((char *)im->rgb,1,n,f)!=n)r= -1;}
 else if(fmt==3)r=xbm(f,im);else r= -1;
 return r||ferror(f)?-1:0;
}
