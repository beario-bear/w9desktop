/* Read only HP-UX 7.0 s300 swap allocation summary, in 1024-byte blocks.
 * The 7.0 kernel has separate backing chunk and per-site chunk tables.
 * The first allocated chunk reserves dmmax/2 blocks for argument space.
 * No inputs, no writes, no caller-supplied kernel paths or symbols.
 */
#include <stdio.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/utsname.h>
#include <nlist.h>
#include <stdlib.h>
#include <string.h>
static struct nlist syms[]={
 {"_chmap"},{"_chmapMAXCHMAP"},{"_chtbl"},{"_chtblMAXCHTBL"},
 {"_swapmap"},{"_nswapmap"},{"_dmmax"},{0}
};
static int fd;
static int rd(addr,p,n)
long addr;char *p;int n;
{
 if(addr<=0||(addr&1)||n<1||n>1048576)return -1;
 if(lseek(fd,addr,0)!=addr)return -1;
 return read(fd,p,n)==n?0:-1;
}
static int value(i,p)
int i;long *p;
{return rd(syms[i].n_value,(char *)p,sizeof(long));}
static unsigned long word(p)
unsigned char *p;
{return ((unsigned long)p[0]<<24)|((unsigned long)p[1]<<16)|((unsigned long)p[2]<<8)|p[3];}
static int sample(total,freep)
long *total,*freep;
{
 long cm,ce,ct,te,mp,mn,dm,cap=0,alloc=0,fr=0,sz,used;
 unsigned char *buf;int n,i;
 if(value(0,&cm)||value(1,&ce)||value(3,&te)||value(4,&mp)||value(5,&mn)||value(6,&dm))return -1;
 ct=syms[2].n_value;
 if(cm<=0||ce<=cm||ce-cm>1048576||(ce-cm)%16||ct<=0||te<=ct||te-ct>1048576||(te-ct)%6||mn<2||mn>65536L||dm<8||dm>1048576L)return -1;
 n=ce-cm;buf=(unsigned char *)malloc(n);if(!buf)return -1;
 if(rd(cm,(char *)buf,n)){free((char *)buf);return -1;}
 for(i=0;i<n;i+=16)if(buf[i]&0x80)cap+=word(buf+i)&0xfffffL;
 free((char *)buf);
 n=te-ct;buf=(unsigned char *)malloc(n);if(!buf)return -1;
 if(rd(ct,(char *)buf,n)){free((char *)buf);return -1;}
 if(!(buf[0]&0x80)){free((char *)buf);return -1;}
 for(i=0;i<n;i+=6)if(buf[i]&0x80)alloc+=word(buf+i)&0xfffffL;
 free((char *)buf);
 n=mn*8;buf=(unsigned char *)malloc(n);if(!buf)return -1;
 if(rd(mp,(char *)buf,n)){free((char *)buf);return -1;}
 for(i=8;i<n;i+=8){sz=word(buf+i);if(!sz)break;if(sz<0||sz>cap){free((char *)buf);return -1;}fr+=sz;if(fr>cap){free((char *)buf);return -1;}}
 free((char *)buf);
 if(i>=n||cap<alloc||alloc<dm/2||fr>alloc-dm/2)return -1;
 used=alloc-dm/2-fr;
 *total=cap-dm/2;*freep=*total-used;
 if(*total<=0||*freep<0||*freep>*total)return -1;
 return 0;
}
int main(argc,argv)
int argc;char **argv;
{
 struct utsname u;long t,f;int i;
 if(argc!=1||uname(&u)<0||strcmp(u.release,"7.0")||strncmp(u.machine,"9000/3",6))return 1;
 nlist("/hp-ux",syms);for(i=0;i<7;i++)if(!syms[i].n_value)return 2;
 fd=open("/dev/kmem",O_RDONLY);if(fd<0){perror("/dev/kmem");return 3;}
 for(i=0;i<3;i++)if(!sample(&t,&f)){close(fd);printf("SWAP %ld %ld\n",t,f);return 0;}
 close(fd);fprintf(stderr,"Swap tables inconsistent or unsupported\n");return 4;
}
