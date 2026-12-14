#include "net.h"
#include <stdarg.h>
#include <stdint.h>

// Ресурс 0 — вход. Ресурсы 1..m — картины.
typedef struct {
    int seq,inside,current,ticket,resource;
    uint64_t seen;
    char answer[160];
} Guest;
static Guest g[PEOPLE+1];
static int cap,m,limit,total,arrived,done,used[ART+1],tickets;
static long long start,stop;
static char history[PEOPLE*(5+4*ART)+4][256];
static int events;

static void record(int id,const char *fmt,...) {
    char body[140];
    va_list ap;
    va_start(ap,fmt);
    vsnprintf(body,sizeof body,fmt,ap);
    va_end(ap);
    int index=events++;
    snprintf(history[index],256,"%05d %7lld мс | гость %d | %s | зал %d/%d | вышло %d/%d\n",
             index,now()-start,id,body,used[0],cap,done,total);
}

// Номер очереди остаётся у гостя до выдачи места.
static int acquire(Guest *p,int r) {
    if (!p->ticket) {
        p->ticket=++tickets;
        p->resource=r;
    }
    if (used[r]>=(r?limit:cap)) return 0;
    for (int i=1;i<=total;i++)
        if (g[i].ticket && g[i].resource==r && g[i].ticket<p->ticket) return 0;
    p->ticket=0;
    used[r]++;
    return 1;
}

static const char *move_guest(int id,int seq,char op,int r) {
    Guest *p=&g[id];
    // Повтор после потери подтверждения не меняет счётчики.
    if (seq==p->seq && seq>0) return p->answer;
    if (seq!=p->seq+1 || r<0 || r>m) return "ERROR неверный запрос";
    int fresh=!p->ticket;
    uint64_t bit=r ? UINT64_C(1)<<(r-1) : 0;
    if (op=='I' && seq==1 && r==m) {
        if (fresh) {
            arrived++;
            record(id,"прибытие");
            if (arrived==total) record(id,"приём новых заявок закрыт");
        }
        if (!acquire(p,0)) {
            if (fresh) record(id,"очередь у входа");
            return "WAIT очередь у входа";
        }
        p->inside=1;
        record(id,"вахтёр разрешил вход");
        record(id,"вход");
        strcpy(p->answer,"OK вахтёр разрешил вход, гость вошёл");
    } else if (op=='B' && p->inside && !p->current && r && !(p->seen&bit)
               && (fresh || p->resource==r)) {
        if (fresh) record(id,"выбор картины %d",r);
        if (!acquire(p,r)) {
            if (fresh) record(id,"ожидание у картины %d",r);
            static char waiting[100]; snprintf(waiting,sizeof waiting,"WAIT ожидание у картины %d",r);
            return waiting;
        }
        p->current=r;
        record(id,"начало осмотра %d (%d/%d)",r,used[r],limit);
        snprintf(p->answer,sizeof p->answer,"OK начало осмотра %d",r);
    } else if (op=='E' && r && p->current==r) {
        p->seen|=bit;
        p->current=0;
        used[r]--;
        record(id,"конец осмотра %d (%d/%d)",r,used[r],limit);
        snprintf(p->answer,sizeof p->answer,"OK конец осмотра %d",r);
    } else if (op=='X' && !r && p->inside && p->seen==(UINT64_MAX>>(64-m))) {
        p->inside=0;
        used[0]--;
        done++;
        record(id,"выход");
        strcpy(p->answer,"OK выход");
        if (done==total) {
            record(id,"день завершён, осмотров %d",total*m);
            stop=now()+3000;
        }
    } else return "ERROR проверьте параметры и порядок действий";
    p->seq=seq;
    return p->answer;
}

// Курсор хранится на стороне наблюдателя. Ответ помещается в одну датаграмму.
static void read_log(char *out,int cursor) {
    int len=snprintf(out,PACKET,"%d ",cursor);
    if (cursor>=events) {
        strcpy(out+len,stop?"END":"IDLE");
        return;
    }
    while (cursor<events) {
        size_t n=strlen(history[cursor]);
        if (len+n>=PACKET) break;
        memcpy(out+len,history[cursor++],n+1);
        len+=(int)n;
    }
}

int main(int argc,char **argv) {
    if (argc!=7) {
        fprintf(stderr,"server IP PORT CAP ART LIMIT TOTAL\n");
        return 2;
    }
    cap=number(argv[3],1,PEOPLE);
    m=number(argv[4],1,ART);
    limit=number(argv[5],1,PEOPLE);
    total=number(argv[6],1,PEOPLE);
    int fd=endpoint(argv,1);
    start=now();
    printf("Вахтёр готов. Ожидается %d гостей\n",total);
    struct pollfd poller={fd,POLLIN,0};
    while (!stop || now()<stop) {
        if (poll(&poller,1,100)<=0) continue;
        struct sockaddr_in peer;
        socklen_t size=sizeof peer;
        char in[100],out[PACKET],op;
        ssize_t n=recvfrom(fd,in,sizeof in-1,0,(void*)&peer,&size);
        if (n<0) continue;
        in[n]=0;
        int id,s,r;
        if (sscanf(in,"R %8d",&s)==1 && s>=0) read_log(out,s);
        else if (sscanf(in,"V %8d %8d %c %8d",&id,&s,&op,&r)==4 && id>=1 && id<=total) {
            const char *reply=move_guest(id,s,op,r);
            snprintf(out,sizeof out,"%d %s",s,reply);
            if (op=='I' || op=='X') printf("Гость %d | %s\n",id,reply);
        } else strcpy(out,"0 ERROR неверный запрос или ID");
        if (sendto(fd,out,strlen(out),0,(void*)&peer,size)<0) perror("sendto");
    }
    close(fd);
    return 0;
}
