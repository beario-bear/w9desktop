/* IJG libjpeg 6b adapter. Errors/short input return to the viewer. */
#include <stdio.h>
#include <setjmp.h>
#include <string.h>
#include "jpeglib.h"
#include "image.h"
struct werr {
    struct jpeg_error_mgr pub;
    jmp_buf jump;
};
static void fail(c)
j_common_ptr c;
{
    struct werr *e=(struct werr *)c->err;
    longjmp(e->jump,1);
}
static void warn(c,level)
j_common_ptr c;
int level;
{
    if(level<0) fail(c);
}
/* Decoder state lives in static storage, not on the longjmp stack.
 * Viewer is single-threaded and decodes one image at a time. */
int wi_jpeg(fp,im)
FILE *fp;
WImage *im;
{
    static struct jpeg_decompress_struct c;
    static struct werr e;
    JSAMPROW row[1];
    memset((char *)&c,0,sizeof(c));
    c.err=jpeg_std_error(&e.pub);
    e.pub.error_exit=fail; e.pub.emit_message=warn;
    if(setjmp(e.jump)) { jpeg_destroy_decompress(&c); return -1; }
    jpeg_create_decompress(&c);
    jpeg_stdio_src(&c,fp);
    if(jpeg_read_header(&c,TRUE)!=JPEG_HEADER_OK) goto bad;
    if(c.image_width>WV_MAXSIDE||c.image_height>WV_MAXSIDE||
       (long)c.image_width*c.image_height>WV_MAXPIX) goto bad;
    if(c.jpeg_color_space==JCS_CMYK||c.jpeg_color_space==JCS_YCCK) goto bad;
    c.out_color_space=JCS_RGB;
    jpeg_start_decompress(&c);
    if(c.output_components!=3||wi_allocate(im,(int)c.output_width,(int)c.output_height,"JPEG")) goto bad;
    while(c.output_scanline<c.output_height) {
        row[0]=im->rgb+(long)c.output_scanline*im->w*3L;
        if(jpeg_read_scanlines(&c,row,1)!=1) goto bad;
    }
    jpeg_finish_decompress(&c); jpeg_destroy_decompress(&c); return 0;
bad:
    jpeg_destroy_decompress(&c); return -1;
}
