/*
 * chat_client.c - select() 로 표준입력과 소켓을 동시에 감시하는 채팅 클라이언트
 *
 * usage: ./chat_client <server_ip> <port>
 * build: gcc -Wall -o chat_client chat_client.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <sys/socket.h>

#define BUFSZ 1024

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s <server_ip> <port>\n", argv[0]);
        return 1;
    }
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[2]));
    inet_pton(AF_INET, argv[1], &addr.sin_addr);
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect");
        return 1;
    }

    fd_set rset;
    char buf[BUFSZ];
    for (;;) {
        FD_ZERO(&rset);
        FD_SET(STDIN_FILENO, &rset);
        FD_SET(fd, &rset);
        if (select(fd + 1, &rset, NULL, NULL, NULL) < 0) { perror("select"); break; }

        if (FD_ISSET(fd, &rset)) {                 /* 서버 -> 화면 */
            ssize_t n = read(fd, buf, sizeof(buf) - 1);
            if (n <= 0) { printf("\n서버와의 연결이 종료되었습니다.\n"); break; }
            buf[n] = '\0';
            fputs(buf, stdout);
            fflush(stdout);
        }
        if (FD_ISSET(STDIN_FILENO, &rset)) {       /* 키보드 -> 서버 */
            /* fgets 는 stdio 버퍼에 데이터를 남겨 select 와 어긋날 수 있어 read 사용 */
            ssize_t n = read(STDIN_FILENO, buf, sizeof(buf) - 1);
            if (n <= 0) break;
            buf[n] = '\0';
            write(fd, buf, n);
            if (strncmp(buf, "/quit", 5) == 0) break;
        }
    }
    close(fd);
    return 0;
}
