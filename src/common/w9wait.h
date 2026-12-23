/* HP Windows/9000 input readiness, HP-UX 7 / K&R C.
 * A timeout is a watchdog or an application timer, not a short poll.
 */
#ifndef W9WAIT_H
#define W9WAIT_H
#include <sys/types.h>
#include <sys/time.h>
#include <time.h>
#include <string.h>
#include <errno.h>
#define W9_IDLE 5000L
static int w9ready;
static void w9pause(ms)
long ms;
{
    struct timeval t;
    if(ms<=0)return;
    t.tv_sec=ms/1000; t.tv_usec=(ms%1000)*1000;
    select(0,0,0,0,&t);
}
static void w9wait(fd,ms,n)
int fd,n;
long ms;
{
    fd_set fds;
    struct timeval t;
    int r;
    if(n>0){w9ready=0;return;}
    if(ms<=0)return;
    /* A readiness notification with no packets may be spurious.
     * Throttle only that case, never normal event delivery. */
    if(w9ready){w9ready=0;w9pause(ms<20?ms:20);return;}
    if(fd<0||fd>=FD_SETSIZE){w9pause(ms<100?ms:100);return;}
    FD_ZERO(&fds); FD_SET(fd,&fds);
    t.tv_sec=ms/1000; t.tv_usec=(ms%1000)*1000;
    r=select(fd+1,&fds,0,0,&t);
    if(r>0)w9ready=1;
    else if(r<0&&errno!=EINTR)w9pause(ms<100?ms:100);
}
static long w9until(deadline)
time_t deadline;
{
    struct timeval t;
    long ms,seconds;
    if(gettimeofday(&t,0)<0)return 1000L;
    seconds=(long)deadline-t.tv_sec;
    if(seconds<0)return 0L;
    if(seconds>6)return W9_IDLE;
    ms=seconds*1000-t.tv_usec/1000;
    if(ms<1)return 1L;
    return ms>W9_IDLE?W9_IDLE:ms;
}
#endif
