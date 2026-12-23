/* Reusable text model/view; no GUI, file or operating-system dependencies. */
#include "textarea.h"
#include <stdio.h>
#include <string.h>
#ifdef __STDC__
#include <stdlib.h>
#else
extern char *malloc();
extern void free();
#endif

int ta_init(t,cap)
TextArea *t;
int cap;
{
    memset((char *)t,0,sizeof(*t));
    if(cap<1) return -1;
    t->data=malloc(cap);
    if(!t->data) return -1;
    t->capacity=t->hi=cap;
    t->rows=t->cols=t->lines=1;
    t->goal = -1;
    return 0;
}
void ta_free(t)
TextArea *t;
{ if(t->data) free(t->data); t->data=0; }
int ta_len(t)
TextArea *t;
{ return t->capacity-(t->hi-t->lo); }
int ta_get(t,p)
TextArea *t;
int p;
{
    if(p<0||p>=ta_len(t)) return -1;
    return (unsigned char)t->data[p<t->lo?p:p+t->hi-t->lo];
}
int ta_read(t,p,s,n)
TextArea *t;
int p,n;
char *s;
{
    int i;
    if(p<0||p>ta_len(t)||n<0) return -1;
    if(n>ta_len(t)-p) n=ta_len(t)-p;
    for(i=0;i<n;i++) s[i]=ta_get(t,p+i);
    return n;
}
void ta_clear(t)
TextArea *t;
{
    t->lo=t->caret=t->anchor=t->top=t->left=0;
    t->hi=t->capacity; t->lines=1; t->dirty=0; t->goal = -1;
}
static void gap(t,p)
TextArea *t;
int p;
{
    while(t->lo>p) t->data[--t->hi]=t->data[--t->lo];
    while(t->lo<p) t->data[t->lo++]=t->data[t->hi++];
}
int ta_select_start(t)
TextArea *t;
{ return t->caret<t->anchor?t->caret:t->anchor; }
int ta_select_end(t)
TextArea *t;
{ return t->caret>t->anchor?t->caret:t->anchor; }
/* Data must not alias the buffer. Validate entire insertion before mutation. */
int ta_replace(t,a,b,s,n)
TextArea *t;
int a,b,n;
char *s;
{
    int i,c;
    if(a<0||b<a||b>ta_len(t)||n<0||n>t->hi-t->lo+b-a) return -1;
    for(i=0;i<n;i++) {
        c=(unsigned char)s[i];
        if(c!=9&&c!=10&&c!=13&&(c<32||c>126)) return -1;
    }
    if(a==b&&!n) return 0;
    for(i=a;i<b;i++) if(ta_get(t,i)==10) t->lines--;
    gap(t,a); t->hi+=b-a;
    for(i=0;i<n;i++) { t->data[t->lo++]=s[i]; if(s[i]==10) t->lines++; }
    t->caret=t->anchor=a+n; t->dirty=1; t->goal = -1;
    return 1;
}
int ta_insert(t,s,n)
TextArea *t;
char *s;
int n;
{ return ta_replace(t,ta_select_start(t),ta_select_end(t),s,n); }
int ta_delete(t,key)
TextArea *t;
int key;
{
    int a=ta_select_start(t),b=ta_select_end(t);
    if(a==b) {
        if(key==WTA_BACKSPACE&&a>0) a--;
        if(key==WTA_DELETE&&b<ta_len(t)) b++;
    }
    return ta_replace(t,a,b,"",0);
}
static int width(c,col)
int c,col;
{ if(c==9) return 8-(col%8); if(c==13) return 2; return 1; }
static int bol(t,p)
TextArea *t;
int p;
{ while(p>0&&ta_get(t,p-1)!=10) p--; return p; }
static int eol(t,p)
TextArea *t;
int p;
{ while(p<ta_len(t)&&ta_get(t,p)!=10) p++; return p; }
static int linepos(t,line)
TextArea *t;
int line;
{
    int p=0;
    while(line>0&&p<ta_len(t)) if(ta_get(t,p++)==10) line--;
    return p;
}
int ta_line(t,p)
TextArea *t;
int p;
{
    int i,line=0;
    if(p>ta_len(t)) p=ta_len(t);
    for(i=0;i<p;i++) if(ta_get(t,i)==10) line++;
    return line;
}
int ta_col(t,p)
TextArea *t;
int p;
{
    int i,col=0;
    if(p>ta_len(t)) p=ta_len(t);
    for(i=bol(t,p);i<p;i++) col+=width(ta_get(t,i),col);
    return col;
}
static int atcol(t,p,col)
TextArea *t;
int p,col;
{
    int x=0,n,c;
    while((c=ta_get(t,p))>=0&&c!=10) {
        n=width(c,x);
        if(col<x+n) { if(col-x>=((n+1)/2)) p++; break; }
        x+=n; p++;
    }
    return p;
}
int ta_pos(t,line,col)
TextArea *t;
int line,col;
{
    if(line<0) line=0;
    if(line>=t->lines) return ta_len(t);
    if(col<0) col=0;
    return atcol(t,linepos(t,line),col);
}
void ta_view(t,rows,cols)
TextArea *t;
int rows,cols;
{
    t->rows=rows>0?rows:1; t->cols=cols>0?cols:1;
    if(t->cols>TA_COLS) t->cols=TA_COLS;
    ta_scroll(t,t->top);
}
void ta_scroll(t,line)
TextArea *t;
int line;
{
    int max=t->lines-t->rows;
    if(max<0) max=0;
    if(line<0) line=0;
    if(line>max) line=max;
    t->top=line;
}
void ta_reveal(t)
TextArea *t;
{
    int r=ta_line(t,t->caret),c=ta_col(t,t->caret);
    if(r<t->top) ta_scroll(t,r);
    else if(r>=t->top+t->rows) ta_scroll(t,r-t->rows+1);
    else ta_scroll(t,t->top);
    if(c<t->left) t->left=c;
    if(c>=t->left+t->cols) t->left=c-t->cols+1;
    if(t->left<0) t->left=0;
}
void ta_move(t,key,extend)
TextArea *t;
int key,extend;
{
    int p=t->caret,line,col;
    if(!extend&&t->caret!=t->anchor&&(key==WTA_LEFT||key==WTA_RIGHT)) {
        p=key==WTA_LEFT?ta_select_start(t):ta_select_end(t);
        t->goal = -1;
    } else if(key==WTA_UP||key==WTA_DOWN||key==WTA_PGUP||key==WTA_PGDN) {
        line=ta_line(t,p);
        col=t->goal;
        if(col<0) col=ta_col(t,p);
        t->goal=col;
        line+=(key==WTA_UP?-1:key==WTA_DOWN?1:key==WTA_PGUP?-t->rows:t->rows);
        if(key==WTA_PGUP) ta_scroll(t,t->top-t->rows);
        if(key==WTA_PGDN) ta_scroll(t,t->top+t->rows);
        if(line<0) line=0;
        if(line>=t->lines) line=t->lines-1;
        p=ta_pos(t,line,col);
    } else {
        t->goal = -1;
        if(key==WTA_LEFT&&p>0) p--;
        if(key==WTA_RIGHT&&p<ta_len(t)) p++;
        if(key==WTA_HOME) p=bol(t,p);
        if(key==WTA_END) p=eol(t,p);
        if(key==WTA_FIRST) p=0;
        if(key==WTA_LAST) p=ta_len(t);
    }
    t->caret=p;
    if(!extend) t->anchor=p;
    ta_reveal(t);
}
void ta_place(t,row,col,extend)
TextArea *t;
int row,col,extend;
{
    t->caret=ta_pos(t,t->top+row,t->left+col);
    if(!extend) t->anchor=t->caret;
    t->goal = -1;
    ta_reveal(t);
}
void ta_all(t)
TextArea *t;
{ t->anchor=0; t->caret=ta_len(t); t->goal = -1; ta_reveal(t); }
/* Render selected/unselected runs of the visible cells. Tabs retain their
 * original byte; CR is shown as ^M to avoid silent newline conversion. */
void ta_render(t,draw,cursor,context)
TextArea *t;
void (*draw)(),(*cursor)();
char *context;
{
    char cells[TA_COLS],sel[TA_COLS];
    int p,r,i,j,k,c,col,n,x,a,b,cr,cc,len=ta_len(t);
    a=ta_select_start(t); b=ta_select_end(t);
    p=linepos(t,t->top);
    for(r=0;r<t->rows;r++) {
        memset(cells,' ',t->cols); memset(sel,0,t->cols);
        col=0;
        if(t->top+r<t->lines) {
            while(p<len&&(c=ta_get(t,p))!=10) {
                n=width(c,col);
                for(k=0;k<n;k++) {
                    x=col+k-t->left;
                    if(x>=0&&x<t->cols) {
                        cells[x]=c==9?' ':c==13?(k?'M':'^'):c;
                        sel[x]=p>=a&&p<b;
                    }
                }
                col+=n; p++;
            }
            if(p<len) {
                x=col-t->left;
                if(x>=0&&x<t->cols) sel[x]=p>=a&&p<b;
                p++;
            }
        }
        for(i=0;i<t->cols;i=j) {
            for(j=i+1;j<t->cols&&sel[j]==sel[i];j++) ;
            (*draw)(context,r,i,cells+i,j-i,(int)sel[i]);
        }
    }
    cr=ta_line(t,t->caret)-t->top; cc=ta_col(t,t->caret)-t->left;
    if(cr>=0&&cr<t->rows&&cc>=0&&cc<t->cols) (*cursor)(context,cr,cc);
}
static char tcells[2][8],tattrs[2][8];
static int tcr,tcc;
static void test_run(ctx,row,col,s,n,selected)
char *ctx,*s;
int row,col,n,selected;
{
    int i;
    if(row>=0&&row<2) for(i=0;i<n&&col+i<8;i++) {
        tcells[row][col+i]=s[i]; tattrs[row][col+i]=selected;
    }
}
static void test_caret(ctx,r,c)
char *ctx;
int r,c;
{ tcr=r; tcc=c; }
int ta_test()
{
    TextArea t; char b[64]; int err=0,n;
    if(ta_init(&t,64)) return 1;
    if(ta_insert(&t,"abc\n\tdef\nxyz",12)!=1||t.lines!=3) err++;
    ta_move(&t,WTA_FIRST,0); ta_move(&t,WTA_DOWN,0);
    if(t.caret!=4) err++;
    ta_move(&t,WTA_END,0);
    if(ta_col(&t,t.caret)!=11) err++;
    ta_move(&t,WTA_UP,0); ta_move(&t,WTA_DOWN,0);
    if(ta_col(&t,t.caret)!=11) err++;
    ta_move(&t,WTA_HOME,0); ta_move(&t,WTA_RIGHT,1);
    if(ta_select_end(&t)-ta_select_start(&t)!=1) err++;
    if(ta_insert(&t,"Q",1)!=1||ta_get(&t,4)!='Q') err++;
    ta_move(&t,WTA_LAST,0); ta_delete(&t,WTA_BACKSPACE);
    n=ta_read(&t,0,b,sizeof(b)-1); b[n]=0;
    if(strcmp(b,"abc\nQdef\nxy")) err++;
    ta_all(&t); if(ta_insert(&t,"\177",1)!=-1||ta_len(&t)!=11) err++;
    ta_all(&t); if(ta_insert(&t,"",0)!=1||ta_len(&t)||t.lines!=1) err++;
    ta_insert(&t,"a\nb\nc",5); ta_view(&t,2,4); ta_reveal(&t);
    if(t.top!=1||ta_pos(&t,2,99)!=5) err++;
    ta_move(&t,WTA_FIRST,0); ta_move(&t,WTA_END,0); ta_delete(&t,WTA_DELETE);
    if(t.lines!=2||ta_get(&t,1)!='b') err++;
    ta_clear(&t);
    ta_insert(&t,"a\tb\nc",5);
    ta_view(&t,2,8); ta_move(&t,WTA_FIRST,0);
    ta_move(&t,WTA_RIGHT,0); ta_move(&t,WTA_RIGHT,1);
    ta_render(&t,test_run,test_caret,(char *)0);
    /* Caret at the right side of a tab causes a one-column horizontal pan. */
    if(t.left!=1||tcells[0][7]!='b'||tattrs[0][0]!=1||tattrs[0][6]!=1||
       tattrs[0][7]||tcr!=0||tcc!=7) err++;
    ta_clear(&t); ta_insert(&t,"a\nb\nc\nd\ne\nf",11);
    ta_view(&t,2,8); ta_move(&t,WTA_FIRST,0); ta_move(&t,WTA_PGDN,0);
    if(t.top!=2||ta_line(&t,t.caret)!=2) err++;
    ta_move(&t,WTA_PGUP,0); if(t.top||t.caret) err++;
    ta_free(&t);
    printf("TextArea tests: %s (%d errors)\n",err?"FAIL":"PASS",err);
    return err!=0;
}
