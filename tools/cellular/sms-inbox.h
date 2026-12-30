/* MIT. Both SMS transports publish the same atomic record to imagent. */
#ifndef REDWOOD_SMS_INBOX_H
#define REDWOOD_SMS_INBOX_H
#include <sys/stat.h>
#include <errno.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static void sms_to_inbox(const char *from,unsigned ref,const char *text)
{
    const char *dir="/var/tmp/redwood-cell/sms-in";
    /* The modem or the network has been told that this text arrived: never drop it for its sender.
     * The sender is the first line of the file, so it must not be empty or hold a line break. */
    char name[64];
    snprintf(name,sizeof(name),"%s",from[0]?from:"Unknown");
    for (char *c=name;*c;c++) if (*c=='\r' || *c=='\n') *c=' ';
    if (mkdir(dir,0700) && errno!=EEXIST) return;
    struct stat st;
    if (lstat(dir,&st) || !S_ISDIR(st.st_mode)) return;
    if (chown(dir,501,501) || chmod(dir,0700)) return;
    char tmp[]="/var/tmp/redwood-cell/sms-in/.incoming.XXXXXX";
    int fd=mkstemp(tmp);
    if (fd<0) return;
    FILE *q=fdopen(fd,"w");
    if (!q) {close(fd);unlink(tmp);return;}
    time_t now=time(NULL);
    char path[160];
    snprintf(path,sizeof(path),"%s/%lld-%u-%s.txt",dir,(long long)now,ref,strrchr(tmp,'.')+1);
    int ok=fprintf(q,"%s\n%lld\n%s",name,(long long)now,text)>0 &&
        !fflush(q) && !fchmod(fd,0600) && !fchown(fd,501,501);
    if (fclose(q) || !ok || rename(tmp,path)) unlink(tmp);
}
#endif
