/*
 * hello_pc.c - 부모/자식 쓰레드가 1초마다 번갈아 "hello parent/child" 출력
 *   - 하나의 이진 플래그(turn) + mutex + 조건변수 사용
 *     turn == 0 : 자식 차례, turn == 1 : 부모 차례
 *
 * usage: ./hello_pc [반복횟수]   (기본 5회)
 * build: gcc -Wall -o hello_pc hello_pc.c -lpthread
 */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <time.h>

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  cond  = PTHREAD_COND_INITIALIZER;
static int turn = 0;          /* 이진 플래그: 0=child, 1=parent */
static int loops;

static void stamp(void)
{
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    printf("[%02d:%02d:%02d] ", tm->tm_hour, tm->tm_min, tm->tm_sec);
}

static void *child(void *arg)
{
    (void)arg;
    for (int i = 0; i < loops; i++) {
        pthread_mutex_lock(&mutex);
        while (turn != 0)
            pthread_cond_wait(&cond, &mutex);
        stamp();
        printf("hello child\n");
        fflush(stdout);
        sleep(1);
        turn = 1;                         /* 부모에게 차례 넘김 */
        pthread_cond_signal(&cond);
        pthread_mutex_unlock(&mutex);
    }
    return NULL;
}

int main(int argc, char *argv[])
{
    pthread_t tid;
    loops = argc > 1 ? atoi(argv[1]) : 5;

    pthread_create(&tid, NULL, child, NULL);

    for (int i = 0; i < loops; i++) {
        pthread_mutex_lock(&mutex);
        while (turn != 1)
            pthread_cond_wait(&cond, &mutex);
        stamp();
        printf("hello parent\n");
        fflush(stdout);
        sleep(1);
        turn = 0;                         /* 자식에게 차례 넘김 */
        pthread_cond_signal(&cond);
        pthread_mutex_unlock(&mutex);
    }

    pthread_join(tid, NULL);
    pthread_mutex_destroy(&mutex);
    pthread_cond_destroy(&cond);
    printf("done.\n");
    return 0;
}
