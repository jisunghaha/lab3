/*
 * webserver.c - TCP 소켓 기반 간단한 HTTP/1.0 웹서버
 *   - GET  : www/ 디렉터리의 정적 파일 전송
 *   - POST : 요청 본문(application/x-www-form-urlencoded)을 파싱하여 결과 페이지 응답
 *   - CGI  : /cgi-bin/ 경로는 fork + exec 로 CGI 프로그램 실행
 *            (REQUEST_METHOD, QUERY_STRING, CONTENT_LENGTH, CONTENT_TYPE 환경변수,
 *             POST 본문은 파이프로 CGI 의 표준입력에 전달)
 *   - 연결마다 쓰레드를 생성하여 동시 처리
 *
 * usage: ./webserver <port> [docroot]   (기본 docroot = ./www)
 * build: gcc -Wall -o webserver webserver.c -lpthread
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <signal.h>
#include <pthread.h>
#include <fcntl.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>

#define BUFSZ   8192
#define MAXBODY (1 << 20)

static const char *docroot = "www";

/* ---------- 유틸 ---------- */
static void send_all(int fd, const char *buf, size_t len)
{
    while (len > 0) {
        ssize_t n = write(fd, buf, len);
        if (n <= 0) return;
        buf += n;
        len -= n;
    }
}

static void send_response(int fd, int code, const char *status,
                          const char *ctype, const char *body, size_t blen)
{
    char hdr[512];
    int n = snprintf(hdr, sizeof(hdr),
                     "HTTP/1.0 %d %s\r\n"
                     "Server: lab3-webserver\r\n"
                     "Content-Type: %s\r\n"
                     "Content-Length: %zu\r\n"
                     "Connection: close\r\n\r\n",
                     code, status, ctype, blen);
    send_all(fd, hdr, n);
    send_all(fd, body, blen);
}

static void send_error(int fd, int code, const char *status)
{
    char body[256];
    int n = snprintf(body, sizeof(body),
                     "<html><body><h1>%d %s</h1></body></html>\n", code, status);
    send_response(fd, code, status, "text/html; charset=utf-8", body, n);
}

static const char *mime_type(const char *path)
{
    const char *ext = strrchr(path, '.');
    if (!ext) return "application/octet-stream";
    if (!strcasecmp(ext, ".html") || !strcasecmp(ext, ".htm")) return "text/html; charset=utf-8";
    if (!strcasecmp(ext, ".txt"))  return "text/plain; charset=utf-8";
    if (!strcasecmp(ext, ".css"))  return "text/css";
    if (!strcasecmp(ext, ".js"))   return "application/javascript";
    if (!strcasecmp(ext, ".png"))  return "image/png";
    if (!strcasecmp(ext, ".jpg") || !strcasecmp(ext, ".jpeg")) return "image/jpeg";
    if (!strcasecmp(ext, ".gif"))  return "image/gif";
    return "application/octet-stream";
}

/* URL 디코딩: %XX -> 문자, '+' -> ' ' */
static void url_decode(char *s)
{
    char *o = s;
    for (; *s; s++, o++) {
        if (*s == '+') *o = ' ';
        else if (*s == '%' && s[1] && s[2]) {
            char hex[3] = { s[1], s[2], 0 };
            *o = (char)strtol(hex, NULL, 16);
            s += 2;
        } else *o = *s;
    }
    *o = '\0';
}

/* ---------- GET: 정적 파일 ---------- */
static void serve_static(int fd, const char *path)
{
    char fpath[1024];
    struct stat st;

    if (strstr(path, "..")) { send_error(fd, 403, "Forbidden"); return; }
    snprintf(fpath, sizeof(fpath), "%s%s", docroot, path);
    if (stat(fpath, &st) == 0 && S_ISDIR(st.st_mode))
        strncat(fpath, "/index.html", sizeof(fpath) - strlen(fpath) - 1);

    int f = open(fpath, O_RDONLY);
    if (f < 0 || fstat(f, &st) < 0) {
        if (f >= 0) close(f);
        send_error(fd, 404, "Not Found");
        return;
    }
    char hdr[512];
    int n = snprintf(hdr, sizeof(hdr),
                     "HTTP/1.0 200 OK\r\nServer: lab3-webserver\r\n"
                     "Content-Type: %s\r\nContent-Length: %lld\r\n"
                     "Connection: close\r\n\r\n",
                     mime_type(fpath), (long long)st.st_size);
    send_all(fd, hdr, n);
    char buf[BUFSZ];
    ssize_t r;
    while ((r = read(f, buf, sizeof(buf))) > 0) send_all(fd, buf, r);
    close(f);
}

/* ---------- POST: 폼 데이터 파싱 ---------- */
static void serve_post(int fd, const char *path, char *body)
{
    char html[BUFSZ];
    int n = snprintf(html, sizeof(html),
                     "<html><head><meta charset=\"utf-8\"><title>POST result</title></head><body>\n"
                     "<h2>POST %s</h2>\n<table border=1>\n<tr><th>key</th><th>value</th></tr>\n",
                     path);
    char *save = NULL;
    for (char *kv = strtok_r(body, "&", &save); kv; kv = strtok_r(NULL, "&", &save)) {
        char *eq = strchr(kv, '=');
        char *val = "";
        if (eq) { *eq = '\0'; val = eq + 1; }
        url_decode(kv);
        url_decode(val);
        n += snprintf(html + n, sizeof(html) - n, "<tr><td>%s</td><td>%s</td></tr>\n", kv, val);
    }
    n += snprintf(html + n, sizeof(html) - n, "</table>\n</body></html>\n");
    send_response(fd, 200, "OK", "text/html; charset=utf-8", html, n);
}

/* ---------- CGI 실행 ---------- */
static void serve_cgi(int fd, const char *method, const char *path,
                      const char *query, const char *ctype,
                      const char *body, size_t blen)
{
    char script[1024];
    snprintf(script, sizeof(script), "%s%s", docroot, path);
    if (strstr(path, "..") || access(script, X_OK) != 0) {
        send_error(fd, 404, "Not Found");
        return;
    }

    int in_pipe[2], out_pipe[2];       /* in: 서버->CGI, out: CGI->서버 */
    pipe(in_pipe);
    pipe(out_pipe);

    pid_t pid = fork();
    if (pid == 0) {                    /* 자식: CGI 프로그램 */
        char clen[32];
        snprintf(clen, sizeof(clen), "%zu", blen);
        setenv("GATEWAY_INTERFACE", "CGI/1.1", 1);
        setenv("REQUEST_METHOD", method, 1);
        setenv("QUERY_STRING", query ? query : "", 1);
        setenv("CONTENT_LENGTH", clen, 1);
        setenv("CONTENT_TYPE", ctype ? ctype : "", 1);
        setenv("SCRIPT_NAME", path, 1);
        dup2(in_pipe[0], STDIN_FILENO);
        dup2(out_pipe[1], STDOUT_FILENO);
        close(in_pipe[0]); close(in_pipe[1]);
        close(out_pipe[0]); close(out_pipe[1]);
        execl(script, script, (char *)NULL);
        perror("execl");
        _exit(1);
    }

    /* 부모: POST 본문을 CGI 표준입력으로 전달 */
    close(in_pipe[0]);
    close(out_pipe[1]);
    if (blen > 0) send_all(in_pipe[1], body, blen);
    close(in_pipe[1]);

    /* CGI 출력("헤더\r\n\r\n본문")을 그대로 클라이언트로 */
    const char *status = "HTTP/1.0 200 OK\r\nServer: lab3-webserver\r\nConnection: close\r\n";
    send_all(fd, status, strlen(status));
    char buf[BUFSZ];
    ssize_t r;
    while ((r = read(out_pipe[0], buf, sizeof(buf))) > 0) send_all(fd, buf, r);
    close(out_pipe[0]);
    waitpid(pid, NULL, 0);
}

/* ---------- 요청 처리 ---------- */
static void *handle_client(void *arg)
{
    int fd = (int)(long)arg;
    char buf[BUFSZ + 1];
    size_t len = 0;
    char *hend = NULL;

    /* 헤더 끝(\r\n\r\n)까지 읽기 */
    while (len < BUFSZ) {
        ssize_t n = read(fd, buf + len, BUFSZ - len);
        if (n <= 0) break;
        len += n;
        buf[len] = '\0';
        if ((hend = strstr(buf, "\r\n\r\n"))) break;
    }
    if (!hend) { close(fd); return NULL; }

    char method[16], uri[1024], ver[16];
    if (sscanf(buf, "%15s %1023s %15s", method, uri, ver) != 3) {
        send_error(fd, 400, "Bad Request");
        close(fd);
        return NULL;
    }
    printf("%s %s %s\n", method, uri, ver);
    fflush(stdout);

    /* 헤더 파싱 */
    size_t clen = 0;
    char ctype[128] = "";
    for (char *line = strstr(buf, "\r\n") + 2; line < hend; ) {
        char *eol = strstr(line, "\r\n");
        if (!strncasecmp(line, "Content-Length:", 15)) clen = strtoul(line + 15, NULL, 10);
        else if (!strncasecmp(line, "Content-Type:", 13)) {
            char *v = line + 13;
            while (*v == ' ') v++;
            snprintf(ctype, sizeof(ctype), "%.*s", (int)(eol - v), v);
        }
        line = eol + 2;
    }

    /* 본문 읽기 */
    char *body = NULL;
    if (clen > 0 && clen < MAXBODY) {
        body = malloc(clen + 1);
        size_t have = len - (hend + 4 - buf);
        if (have > clen) have = clen;
        memcpy(body, hend + 4, have);
        while (have < clen) {
            ssize_t n = read(fd, body + have, clen - have);
            if (n <= 0) break;
            have += n;
        }
        clen = have;
        body[clen] = '\0';
    }

    /* URI 를 path 와 query 로 분리 */
    char *query = strchr(uri, '?');
    if (query) *query++ = '\0';

    if (!strncmp(uri, "/cgi-bin/", 9)) {
        serve_cgi(fd, method, uri, query, ctype, body, body ? clen : 0);
    } else if (!strcmp(method, "GET")) {
        serve_static(fd, uri);
    } else if (!strcmp(method, "POST")) {
        serve_post(fd, uri, body ? body : "");
    } else {
        send_error(fd, 501, "Not Implemented");
    }

    free(body);
    close(fd);
    return NULL;
}

int main(int argc, char *argv[])
{
    setvbuf(stdout, NULL, _IOLBF, 0);   /* 로그 줄 단위 출력 */
    if (argc < 2) {
        fprintf(stderr, "usage: %s <port> [docroot]\n", argv[0]);
        return 1;
    }
    if (argc > 2) docroot = argv[2];
    signal(SIGPIPE, SIG_IGN);

    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(atoi(argv[1]));
    if (bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) { perror("bind"); return 1; }
    listen(lfd, 16);
    printf("web server running on http://localhost:%s/  (docroot=%s)\n", argv[1], docroot);
    fflush(stdout);

    for (;;) {
        int cfd = accept(lfd, NULL, NULL);
        if (cfd < 0) continue;
        pthread_t t;
        pthread_create(&t, NULL, handle_client, (void *)(long)cfd);
        pthread_detach(t);
    }
}
