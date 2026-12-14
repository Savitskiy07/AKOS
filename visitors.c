#include "net.h"
#include <sys/wait.h>

static void delay(int lo,int hi) {
    poll(NULL,0,lo+rand()%(hi-lo+1));
}

static int id,seq,fd;
static void action(char op,int art) {
    char msg[80];
    snprintf(msg,sizeof msg,"V %d %d %c %d",id,++seq,op,art);
    for (;;) {
        char *reply=exchange(fd,msg,seq);
        printf("Гость %d | %s\n",id,reply);
        if (!strncmp(reply,"OK",2)) return;
        if (strncmp(reply,"WAIT",4)) exit(1);
        poll(NULL,0,40);
    }
}

static void visit(char **argv,int count,int lo,int hi,int shuffle) {
    fd=endpoint(argv,0);
    int order[ART];
    for (int i=0;i<count;i++) order[i]=i+1;
    // Перестановка Фишера — Йетса без повторений.
    if (shuffle) for (int i=count-1;i>0;i--) {
        int j=rand()%(i+1),tmp=order[i];
        order[i]=order[j];
        order[j]=tmp;
    }
    action('I',count);
    for (int i=0;i<count;i++) {
        action('B',order[i]);
        delay(lo,hi);
        action('E',order[i]);
    }
    action('X',0);
    close(fd);
}

int main(int argc,char **argv) {
    if (argc!=11 || (strcmp(argv[9],"random") && strcmp(argv[9],"ordered"))) {
        fprintf(stderr,"visitors IP PORT FIRST N ART ARR_MIN ARR_MAX VIEW_MS STRATEGY SEED\n");
        return 2;
    }
    int first=number(argv[3],1,PEOPLE),n=number(argv[4],1,PEOPLE-first+1);
    int count=number(argv[5],1,ART),a=number(argv[6],0,60000);
    int b=number(argv[7],a,60000),v=number(argv[8],1,60000);
    unsigned seed=number(argv[10],0,1000000000);
    srand(seed);
    int failed=0,st;
    for (id=first;id<first+n;id++) {
        delay(a,b);
        pid_t pid=fork();
        if (pid<0) fail("fork");
        if (!pid) {
            srand(seed+id);
            visit(argv,count,v,v,!strcmp(argv[9],"random"));
            return 0;
        }
        // Забираем завершившихся детей даже при длинных интервалах.
        while (waitpid(-1,&st,WNOHANG)>0) failed |= st!=0;
    }
    while (wait(&st)>0) failed |= st!=0;
    return failed;
}
