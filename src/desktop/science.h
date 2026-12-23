/* W9 scientific expression evaluator, ANSI/K&R-compatible. */
#ifndef W9SCIENCE
#define W9SCIENCE
#include <math.h>
#include <errno.h>
#include <ctype.h>
#include <float.h>
#define SCI_PI 3.14159265358979323846
static char *sc;
static int scerr,scdepth,scmode;
static double scmem,scans;
static double scsum,scm2,scmean;
static long scn;
static double scexpr(),scunary();
static void scskip(){while(*sc==' '||*sc=='\t')sc++;}
static double scangle(){return scmode==0?SCI_PI/180.0:scmode==2?SCI_PI/200.0:1.0;}
static double scfinite(v) double v;{if(v!=v||v>1e99||v< -1e99||errno){scerr=1;return 0;}return v;}
static double scatom(){
 double v=0,a;char word[16],*end;int n=0,i;
 scskip();if(++scdepth>64){scerr=1;--scdepth;return 0;}
 if(*sc=='('){sc++;v=scexpr();scskip();if(*sc==')')sc++;else scerr=1;}
 else if(isdigit((unsigned char)*sc)||*sc=='.'){
  v=strtod(sc,&end);if(end==sc)scerr=1;else sc=end;
 }else if(isalpha((unsigned char)*sc)){
  while(isalpha((unsigned char)*sc)){if(n<15)word[n++]=*sc;sc++;}word[n]=0;
  if(!strcmp(word,"pi"))v=SCI_PI;
  else if(!strcmp(word,"ans"))v=scans;
  else if(!strcmp(word,"mem"))v=scmem;
  else {
   scskip();if(*sc!='('){scerr=1;--scdepth;return 0;}
   sc++;a=scexpr();scskip();if(*sc==')')sc++;else scerr=1;
   if(!strcmp(word,"sin"))v=sin(a*scangle());
   else if(!strcmp(word,"cos"))v=cos(a*scangle());
   else if(!strcmp(word,"tan")){if(fabs(cos(a*scangle()))<1e-14)scerr=1;else v=tan(a*scangle());}
   else if(!strcmp(word,"asin")){if(fabs(a)>1)scerr=1;else v=asin(a)/scangle();}
   else if(!strcmp(word,"acos")){if(fabs(a)>1)scerr=1;else v=acos(a)/scangle();}
   else if(!strcmp(word,"atan"))v=atan(a)/scangle();
   else if(!strcmp(word,"sinh"))v=sinh(a);
   else if(!strcmp(word,"cosh"))v=cosh(a);
   else if(!strcmp(word,"tanh"))v=tanh(a);
   else if(!strcmp(word,"sqrt")){if(a<0)scerr=1;else v=sqrt(a);}
   else if(!strcmp(word,"log")){if(a<=0)scerr=1;else v=log10(a);}
   else if(!strcmp(word,"ln")){if(a<=0)scerr=1;else v=log(a);}
   else if(!strcmp(word,"exp"))v=exp(a);
   else if(!strcmp(word,"ten"))v=pow(10.0,a);
   else if(!strcmp(word,"inv")){if(a==0)scerr=1;else v=1/a;}
   else if(!strcmp(word,"abs"))v=fabs(a);
   else scerr=1;
  }
 }else scerr=1;
 scskip();
 while(*sc=='!'||*sc=='%'){
  if(*sc++=='%')v/=100;
  else if(v<0||v>69||v!=floor(v))scerr=1;
  else {a=1;for(i=2;i<=(int)v;i++)a*=i;v=a;}
  scskip();
 }
 --scdepth;return scfinite(v);
}
static double scpower(){double v,w;v=scatom();scskip();if(*sc=='^'){sc++;w=scunary();if(v==0&&w<=0)scerr=1;else if(v<0&&w!=floor(w))scerr=1;else v=pow(v,w);}return scfinite(v);}
static double scunary(){double v;int sign=1;scskip();if(++scdepth>64){scerr=1;--scdepth;return 0;}while(*sc=='+'||*sc=='-'){if(*sc++=='-')sign=-sign;scskip();}v=sign*scpower();--scdepth;return v;}
static double scterm(){double v,w;int k;v=scunary();scskip();while(*sc=='*'||*sc=='/'){k=*sc++;w=scunary();if(k=='*')v*=w;else if(w==0)scerr=1;else v/=w;v=scfinite(v);scskip();}return v;}
static double scexpr(){double v,w;int k;v=scterm();scskip();while(*sc=='+'||*sc=='-'){k=*sc++;w=scterm();v=scfinite(k=='+'?v+w:v-w);scskip();}return v;}
static int sceval(s,out) char *s;double *out;{double v;sc=s;scerr=scdepth=0;errno=0;v=scexpr();scskip();if(*sc||scerr)return 0;*out=v;return 1;}
static void scadd(v) double v;{double d;scn++;d=v-scmean;scmean+=d/scn;scm2+=d*(v-scmean);scsum+=v;}
static int sctest(){double v;int i,ok=1;static char *e[]={"2+3*4","(2+3)*4","2^3^2","-2^2","2^-3","sin(30)","asin(0.5)","sqrt(81)","log(1000)","ln(exp(2))","5!","20%","1e-3","inv(4)","cos(180)","1/0","sqrt(-1)","tan(90)","2+","(3","(-2)^0.5","5.1!"};static double a[]={14,20,512,-4,.125,.5,30,9,3,2,120,.2,.001,.25,-1};
 for(i=0;i<22;i++){int yes=sceval(e[i],&v);if(i<15?(!yes||fabs(v-a[i])>1e-8):yes){printf("FAIL %s\n",e[i]);ok=0;}}
 scmode=1;ok=ok&&sceval("sin(pi/2)",&v)&&fabs(v-1)<1e-8;scmode=2;ok=ok&&sceval("cos(200)",&v)&&fabs(v+1)<1e-8;scmode=0;
 scadd(1.0);scadd(2.0);scadd(3.0);ok=ok&&scn==3&&scmean==2&&scm2==2;scn=0;scmean=scm2=scsum=0;
 puts(ok?"Scientific calculator regression PASS":"Scientific calculator regression FAIL");return ok?0:1;
}
#endif
