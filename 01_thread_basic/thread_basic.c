/*
 * thread_basic.c - pthread 기본 함수 실습
 *   pthread_create / pthread_join / pthread_exit / pthread_detach / pthread_self
 *   + 뮤텍스를 이용한 공유 카운터 보호 (경쟁 조건 비교)
 *
 * build: gcc -Wall -o thread_basic thread_basic.c -lpthread
 */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>

#define NTHREADS 4
#define NLOOP    1000000

static long counter_unsafe = 0;
static long counter_safe   = 0;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

struct targ {
    int id;
    int n;
};

/* 1부터 n까지의 합을 계산하여 pthread_exit 로 반환 */
static void *sum_worker(void *arg)
{
    struct targ *a = arg;
    long *sum = malloc(sizeof(long));
    *sum = 0;
    for (int i = 1; i <= a->n; i++)
        *sum += i;
    printf("  [thread %d] sum(1..%d) 계산 완료\n", a->id, a->n);
    pthread_exit(sum);
}

/* 공유 변수 증가: 보호 없이 / 뮤텍스로 보호 */
static void *count_worker(void *arg)
{
    (void)arg;
    for (int i = 0; i < NLOOP; i++) {
        counter_unsafe++;                 /* race condition 발생 */
        pthread_mutex_lock(&lock);
        counter_safe++;                   /* 임계 구역 */
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}

static void *detached_worker(void *arg)
{
    (void)arg;
    printf("  [detached] 분리된 쓰레드 실행 - join 없이 자원 자동 회수\n");
    return NULL;
}

int main(void)
{
    pthread_t tid[NTHREADS];
    struct targ args[NTHREADS];

    printf("== 1. pthread_create / pthread_join / pthread_exit ==\n");
    printf("main thread (pid=%d) 시작\n", getpid());
    for (int i = 0; i < NTHREADS; i++) {
        args[i].id = i;
        args[i].n  = (i + 1) * 100;
        if (pthread_create(&tid[i], NULL, sum_worker, &args[i]) != 0) {
            perror("pthread_create");
            exit(1);
        }
    }
    for (int i = 0; i < NTHREADS; i++) {
        void *ret;
        pthread_join(tid[i], &ret);
        printf("main: thread %d 반환값 = %ld\n", i, *(long *)ret);
        free(ret);
    }

    printf("\n== 2. pthread_detach ==\n");
    pthread_t dt;
    pthread_create(&dt, NULL, detached_worker, NULL);
    pthread_detach(dt);
    usleep(100000);

    printf("\n== 3. mutex 를 이용한 공유 변수 보호 (%d threads x %d) ==\n",
           NTHREADS, NLOOP);
    for (int i = 0; i < NTHREADS; i++)
        pthread_create(&tid[i], NULL, count_worker, NULL);
    for (int i = 0; i < NTHREADS; i++)
        pthread_join(tid[i], NULL);
    printf("기대값          : %d\n", NTHREADS * NLOOP);
    printf("mutex 미사용    : %ld\n", counter_unsafe);
    printf("mutex 사용      : %ld\n", counter_safe);

    pthread_mutex_destroy(&lock);
    return 0;
}
