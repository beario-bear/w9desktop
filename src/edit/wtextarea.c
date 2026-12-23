#include <starbase.c.h>
#include <window.h>
#include "wtextarea.h"
struct paint {
    TextArea *t;
    int gd,x,y,fg,bg,w,h,showcaret;
};
static void run(ctx,row,col,s,n,selected)
char *ctx,*s;
int row,col,n,selected;
{
    struct paint *p=(struct paint *)ctx;
    int x=p->x+col*WTA_CW,y=p->y+row*WTA_CH;
    if(x<0||y<0||y+WTA_CH>p->h||x>=p->w) return;
    if(n>(p->w-x)/WTA_CW) n=(p->w-x)/WTA_CW;
    if(n<=0) return;
    fm_colors(p->gd,selected?p->bg:p->fg,selected?p->fg:p->bg);
    fm_write(p->gd,x,y,s,n,FALSE,TRUE);
}
static void caret(ctx,row,col)
char *ctx;
int row,col;
{
    struct paint *p=(struct paint *)ctx;
    int x=p->x+col*WTA_CW,y=p->y+row*WTA_CH;
    if(!p->showcaret||x<0||y<0||y+WTA_CH>p->h||x+2>p->w) return;
    fill_color_index(p->gd,p->t->caret<p->t->anchor?p->bg:p->fg);
    interior_style(p->gd,INT_SOLID,FALSE);
    dcrectangle(p->gd,x,y,x+1,y+WTA_CH-1);
}
void wta_draw(t,gd,x,y,w,h,fg,bg,showcaret)
TextArea *t;
int gd,x,y,w,h,fg,bg,showcaret;
{
    struct paint p;
    p.t=t; p.gd=gd; p.x=x; p.y=y; p.w=w; p.h=h;
    p.fg=fg; p.bg=bg; p.showcaret=showcaret;
    ta_render(t,run,caret,(char *)&p);
}
int wta_decode(control,data,cmd,byte,shift)
int control,data,*cmd,*byte,*shift;
{
    *cmd=0; *byte = -1; *shift=(control&K_SHIFT_B)!=0;
    if(control&(K_EVENT|K_UP)) return 0;
    if(control&K_SPECIAL) {
        switch(data) {
        case K_LEFT_ARROW:*cmd=WTA_LEFT; break;
        case K_RIGHT_ARROW:*cmd=WTA_RIGHT; break;
        case K_UP_ARROW:*cmd=WTA_UP; break;
        case K_DOWN_ARROW:*cmd=WTA_DOWN; break;
        case K_HOME_ARROW:*cmd=(control&K_CONTROL_B)?WTA_FIRST:WTA_HOME; break;
        case K_PREV:*cmd=WTA_PGUP; break;
        case K_NEXT:*cmd=WTA_PGDN; break;
        case K_DELETE_CHAR:*cmd=WTA_DELETE; break;
        case K_BACKSPACE:*cmd=WTA_BACKSPACE; break;
        case K_TAB:*byte=9; break;
        case K_RETURN:case K_ENTER:case K_NP_ENTER:*byte=13; break;
        case K_STOP:*byte=27; break;
        default:return 0;
        }
    } else {
        if((control&K_CONTROL_B)&&data>=64&&data<128) data&=31;
        *byte=data;
    }
    return 1;
}
