#include "net.h"

int main(int argc,char **argv) {
    if (argc!=3 && argc!=4) {
        fprintf(stderr,"observer IP PORT [NEXT_EVENT]\n");
        return 2;
    }
    int fd=endpoint(argv,0);
    int cursor=argc==4 ? number(argv[3],0,80000) : 0;
    for (;;) {
        char msg[40];
        snprintf(msg,sizeof msg,"R %d",cursor);
        char *data=exchange(fd,msg,cursor);
        if (!strcmp(data,"END")) break;
        if (!strcmp(data,"IDLE")) {
            poll(NULL,0,50);
            continue;
        }
        fputs(data,stdout);
        for (;*data;data++) if (*data=='\n') cursor++;
    }
    close(fd);
    return 0;
}
