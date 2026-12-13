/*
 * echo_server.c - TCP 에코 서버 (socket/bind/listen/accept/read/write)
 *
 * usage: ./echo_server <port>
 * build: gcc -Wall -o echo_server echo_server.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define BUFSZ 1024

int main(int argc, char *argv[])
{
    setvbuf(stdout, NULL, _IOLBF, 0);   /* 로그 줄 단위 출력 */
    if (argc != 2) {
        fprintf(stderr, "usage: %s <port>\n", argv[0]);
        return 1;
    }

    int sfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sfd < 0) { perror("socket"); return 1; }

    int opt = 1;
    setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(atoi(argv[1]));

    if (bind(sfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) { perror("bind"); return 1; }
    if (listen(sfd, 5) < 0) { perror("listen"); return 1; }
    printf("echo server listening on port %s ...\n", argv[1]);

    for (;;) {
        struct sockaddr_in caddr;
        socklen_t clen = sizeof(caddr);
        int cfd = accept(sfd, (struct sockaddr *)&caddr, &clen);
        if (cfd < 0) { perror("accept"); continue; }

        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &caddr.sin_addr, ip, sizeof(ip));
        printf("connected: %s:%d\n", ip, ntohs(caddr.sin_port));

        char buf[BUFSZ];
        ssize_t n;
        while ((n = read(cfd, buf, sizeof(buf) - 1)) > 0) {
            buf[n] = '\0';
            printf("recv(%zd bytes): %s", n, buf);
            write(cfd, buf, n);                /* 받은 그대로 돌려줌 */
        }
        printf("disconnected: %s:%d\n", ip, ntohs(caddr.sin_port));
        close(cfd);
    }
    close(sfd);
    return 0;
}
