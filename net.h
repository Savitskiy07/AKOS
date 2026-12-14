#pragma once
#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

enum { PEOPLE=300, ART=64, PACKET=1400 };

static inline void fail(const char *msg) {
    perror(msg);
    exit(1);
}

static inline int number(const char *s, int lo, int hi) {
    char *end;
    long n=strtol(s,&end,10);
    if (!*s || *end || n<lo || n>hi) {
        fprintf(stderr,"Ожидалось число %d..%d, получено %s\n",lo,hi,s);
        exit(2);
    }
    return (int)n;
}

static inline long long now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return t.tv_sec*1000LL+t.tv_nsec/1000000;
}

static inline int endpoint(char **argv, int server) {
    struct sockaddr_in a={.sin_family=AF_INET,
        .sin_port=htons(number(argv[2],1,65535))};
    if (inet_pton(AF_INET,argv[1],&a.sin_addr)!=1) {
        fprintf(stderr,"Нужен IPv4-адрес\n");
        exit(2);
    }
    int fd=socket(AF_INET,SOCK_DGRAM,0);
    if (fd<0) fail("socket");
    if (server ? bind(fd,(void*)&a,sizeof a) : connect(fd,(void*)&a,sizeof a))
        fail("UDP");
    setvbuf(stdout,NULL,_IOLBF,0);
    return fd;
}

// Повторяем один запрос до получения ответа с нужным номером.
static inline char *exchange(int fd,const char *request,int seq) {
    static char buf[PACKET+1];
    struct pollfd p={fd,POLLIN,0};
    for (int i=0;i<50;i++) {
        if (send(fd,request,strlen(request),0)<0) fail("send");
        if (poll(&p,1,200)<=0) continue;
        ssize_t n=recv(fd,buf,PACKET,0);
        if (n<0) fail("recv");
        buf[n]=0;
        int id,pos=0;
        if (sscanf(buf,"%d %n",&id,&pos)==1 && id==seq && pos)
            return buf+pos;
    }
    fprintf(stderr,"Нет ответа сервера\n");
    exit(1);
}
