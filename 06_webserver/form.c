/*
 * form.c - CGI 프로그램 (www/cgi-bin/form.cgi 로 컴파일)
 *   GET  : QUERY_STRING 에서 파라미터를 읽음
 *   POST : 표준입력에서 CONTENT_LENGTH 만큼 읽음
 *
 * build: gcc -Wall -o www/cgi-bin/form.cgi form.c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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

int main(void)
{
    const char *method = getenv("REQUEST_METHOD");
    const char *qs     = getenv("QUERY_STRING");
    const char *cl     = getenv("CONTENT_LENGTH");
    char data[4096] = "";

    if (method && strcmp(method, "POST") == 0) {
        size_t n = cl ? strtoul(cl, NULL, 10) : 0;
        if (n >= sizeof(data)) n = sizeof(data) - 1;
        n = fread(data, 1, n, stdin);
        data[n] = '\0';
    } else if (qs) {
        snprintf(data, sizeof(data), "%s", qs);
    }

    time_t t = time(NULL);
    char ts[64];
    strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", localtime(&t));

    printf("Content-Type: text/html; charset=utf-8\r\n\r\n");
    printf("<html><head><meta charset=\"utf-8\"><title>CGI</title></head><body>\n");
    printf("<h2>CGI 실행 결과</h2>\n");
    printf("<p>REQUEST_METHOD = %s<br>\n", method ? method : "");
    printf("raw data = %s<br>\n", data);
    printf("server time = %s</p>\n<ul>\n", ts);

    char *save = NULL;
    for (char *kv = strtok_r(data, "&", &save); kv; kv = strtok_r(NULL, "&", &save)) {
        char *eq = strchr(kv, '=');
        char *val = "";
        if (eq) { *eq = '\0'; val = eq + 1; }
        url_decode(kv);
        url_decode(val);
        printf("<li>%s = %s</li>\n", kv, val);
    }
    printf("</ul>\n</body></html>\n");
    return 0;
}
