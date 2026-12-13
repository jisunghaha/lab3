/*
 * chat_server.c - select() 기반 다중 클라이언트 채팅 서버
 *   - 첫 줄을 닉네임으로 등록
 *   - 받은 메시지를 다른 모든 클라이언트에게 브로드캐스트
 *   - 명령: /who (접속자 목록), /quit (종료)
 *
 * usage: ./chat_server <port>
 * build: gcc -Wall -o chat_server chat_server.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <sys/socket.h>

#define MAXCLI 32
#define BUFSZ  1024
#define NAMESZ 32

typedef struct {
    int fd;                  /* -1 이면 빈 슬롯 */
    char name[NAMESZ];       /* "" 이면 닉네임 미등록 */
    char ip[INET_ADDRSTRLEN];
    int port;
} client_t;

static client_t cli[MAXCLI];

static void send_str(int fd, const char *s) { write(fd, s, strlen(s)); }

/* except 를 제외한 등록된 모든 클라이언트에게 전송 */
static void broadcast(int except, const char *msg)
{
    for (int i = 0; i < MAXCLI; i++)
        if (cli[i].fd >= 0 && cli[i].fd != except && cli[i].name[0])
            send_str(cli[i].fd, msg);
}

static void remove_client(int i, fd_set *all)
{
    char msg[BUFSZ];
    printf("[-] %s (%s:%d) left\n",
           cli[i].name[0] ? cli[i].name : "?", cli[i].ip, cli[i].port);
    if (cli[i].name[0]) {
        snprintf(msg, sizeof(msg), "*** %s 님이 퇴장했습니다.\n", cli[i].name);
        broadcast(cli[i].fd, msg);
    }
    FD_CLR(cli[i].fd, all);
    close(cli[i].fd);
    cli[i].fd = -1;
    cli[i].name[0] = '\0';
}

static void chomp(char *s)
{
    size_t n = strlen(s);
    while (n && (s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = '\0';
}

int main(int argc, char *argv[])
{
    setvbuf(stdout, NULL, _IOLBF, 0);   /* 로그 줄 단위 출력 */
    if (argc != 2) {
        fprintf(stderr, "usage: %s <port>\n", argv[0]);
        return 1;
    }
    for (int i = 0; i < MAXCLI; i++) cli[i].fd = -1;

    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(atoi(argv[1]));
    if (bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) { perror("bind"); return 1; }
    listen(lfd, 10);
    printf("chat server (select) listening on port %s\n", argv[1]);

    fd_set all, rset;
    FD_ZERO(&all);
    FD_SET(lfd, &all);
    int maxfd = lfd;

    for (;;) {
        rset = all;
        if (select(maxfd + 1, &rset, NULL, NULL, NULL) < 0) { perror("select"); break; }

        /* 1) 새 연결 */
        if (FD_ISSET(lfd, &rset)) {
            struct sockaddr_in ca;
            socklen_t cl = sizeof(ca);
            int cfd = accept(lfd, (struct sockaddr *)&ca, &cl);
            int slot = -1;
            for (int i = 0; i < MAXCLI; i++) if (cli[i].fd < 0) { slot = i; break; }
            if (slot < 0) {
                send_str(cfd, "server full\n");
                close(cfd);
            } else {
                cli[slot].fd = cfd;
                cli[slot].name[0] = '\0';
                inet_ntop(AF_INET, &ca.sin_addr, cli[slot].ip, sizeof(cli[slot].ip));
                cli[slot].port = ntohs(ca.sin_port);
                FD_SET(cfd, &all);
                if (cfd > maxfd) maxfd = cfd;
                printf("[+] connection from %s:%d (fd=%d)\n",
                       cli[slot].ip, cli[slot].port, cfd);
                send_str(cfd, "닉네임을 입력하세요: ");
            }
        }

        /* 2) 기존 클라이언트로부터의 데이터 */
        for (int i = 0; i < MAXCLI; i++) {
            if (cli[i].fd < 0 || !FD_ISSET(cli[i].fd, &rset)) continue;

            char buf[BUFSZ], msg[BUFSZ + NAMESZ + 16];
            ssize_t n = read(cli[i].fd, buf, sizeof(buf) - 1);
            if (n <= 0) { remove_client(i, &all); continue; }
            buf[n] = '\0';
            chomp(buf);
            if (buf[0] == '\0') continue;

            if (cli[i].name[0] == '\0') {               /* 닉네임 등록 */
                snprintf(cli[i].name, NAMESZ, "%s", buf);
                printf("[*] fd=%d registered as '%s'\n", cli[i].fd, cli[i].name);
                snprintf(msg, sizeof(msg), "*** %s 님 환영합니다! (/who, /quit)\n", cli[i].name);
                send_str(cli[i].fd, msg);
                snprintf(msg, sizeof(msg), "*** %s 님이 입장했습니다.\n", cli[i].name);
                broadcast(cli[i].fd, msg);
            } else if (strcmp(buf, "/quit") == 0) {
                remove_client(i, &all);
            } else if (strcmp(buf, "/who") == 0) {
                send_str(cli[i].fd, "*** 접속자:");
                for (int j = 0; j < MAXCLI; j++)
                    if (cli[j].fd >= 0 && cli[j].name[0]) {
                        snprintf(msg, sizeof(msg), " %s", cli[j].name);
                        send_str(cli[i].fd, msg);
                    }
                send_str(cli[i].fd, "\n");
            } else {                                    /* 일반 메시지 */
                snprintf(msg, sizeof(msg), "[%s] %s\n", cli[i].name, buf);
                printf("%s", msg);
                broadcast(cli[i].fd, msg);
            }
        }
    }
    close(lfd);
    return 0;
}
