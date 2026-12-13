/*
 * bounded_buffer.c - 생산자/소비자 문제 (제한 버퍼, Bounded Buffer)
 *   - 원형 큐 + mutex + 조건변수(not_full, not_empty)
 *   - 생산자, 소비자 쓰레드 개수를 인자로 지정 (각각 둘 이상 가능)
 *
 * usage: ./bounded_buffer [생산자수] [소비자수] [생산자당 생산개수] [버퍼크기]
 * build: gcc -Wall -o bounded_buffer bounded_buffer.c -lpthread
 */
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>

typedef struct {
    int *buf;
    int size;        /* 버퍼 용량 */
    int count;       /* 현재 저장된 항목 수 */
    int in, out;     /* 원형 큐 인덱스 */
    pthread_mutex_t mutex;
    pthread_cond_t not_full;
    pthread_cond_t not_empty;
} bbuf_t;

static bbuf_t bb;
static int nitems;            /* 생산자 1개당 생산 개수 */
static int total_consumed = 0;
static int total_target;      /* 전체 생산 개수 */

static void bb_init(bbuf_t *b, int size)
{
    b->buf = malloc(sizeof(int) * size);
    b->size = size;
    b->count = b->in = b->out = 0;
    pthread_mutex_init(&b->mutex, NULL);
    pthread_cond_init(&b->not_full, NULL);
    pthread_cond_init(&b->not_empty, NULL);
}

static void bb_destroy(bbuf_t *b)
{
    free(b->buf);
    pthread_mutex_destroy(&b->mutex);
    pthread_cond_destroy(&b->not_full);
    pthread_cond_destroy(&b->not_empty);
}

/* 버퍼가 가득 차 있으면 대기 후 삽입 */
static void bb_put(bbuf_t *b, int item, int pid)
{
    pthread_mutex_lock(&b->mutex);
    while (b->count == b->size) {
        printf("        [P%d] 버퍼 FULL -> 대기\n", pid);
        pthread_cond_wait(&b->not_full, &b->mutex);
    }
    b->buf[b->in] = item;
    b->in = (b->in + 1) % b->size;
    b->count++;
    printf("[P%d] produce %4d   (buffer %d/%d)\n", pid, item, b->count, b->size);
    pthread_cond_signal(&b->not_empty);
    pthread_mutex_unlock(&b->mutex);
}

/* 버퍼가 비어 있으면 대기 후 꺼냄. 모든 항목 소비 완료 시 -1 반환 */
static int bb_get(bbuf_t *b, int cid)
{
    pthread_mutex_lock(&b->mutex);
    while (b->count == 0) {
        if (total_consumed >= total_target) {      /* 종료 조건 */
            pthread_mutex_unlock(&b->mutex);
            return -1;
        }
        printf("        [C%d] 버퍼 EMPTY -> 대기\n", cid);
        pthread_cond_wait(&b->not_empty, &b->mutex);
    }
    int item = b->buf[b->out];
    b->out = (b->out + 1) % b->size;
    b->count--;
    total_consumed++;
    printf("                         [C%d] consume %4d   (buffer %d/%d)\n",
           cid, item, b->count, b->size);
    if (total_consumed >= total_target)
        pthread_cond_broadcast(&b->not_empty);     /* 대기 중인 소비자 깨워 종료 */
    pthread_cond_signal(&b->not_full);
    pthread_mutex_unlock(&b->mutex);
    return item;
}

static void *producer(void *arg)
{
    int id = (int)(long)arg;
    for (int i = 0; i < nitems; i++) {
        int item = id * 100 + i;          /* P0: 0~, P1: 100~, ... */
        bb_put(&bb, item, id);
        usleep(rand() % 200000);
    }
    return NULL;
}

static void *consumer(void *arg)
{
    int id = (int)(long)arg;
    int cnt = 0;
    while (bb_get(&bb, id) >= 0) {
        cnt++;
        usleep(rand() % 300000);
    }
    return (void *)(long)cnt;
}

int main(int argc, char *argv[])
{
    int np    = argc > 1 ? atoi(argv[1]) : 2;
    int nc    = argc > 2 ? atoi(argv[2]) : 2;
    nitems    = argc > 3 ? atoi(argv[3]) : 5;
    int bsize = argc > 4 ? atoi(argv[4]) : 3;
    total_target = np * nitems;

    printf("Producers=%d  Consumers=%d  Items/producer=%d  BufferSize=%d\n",
           np, nc, nitems, bsize);
    printf("------------------------------------------------------------\n");

    srand(1234);
    bb_init(&bb, bsize);

    pthread_t *pt = malloc(sizeof(pthread_t) * np);
    pthread_t *ct = malloc(sizeof(pthread_t) * nc);
    for (long i = 0; i < nc; i++) pthread_create(&ct[i], NULL, consumer, (void *)i);
    for (long i = 0; i < np; i++) pthread_create(&pt[i], NULL, producer, (void *)i);

    for (int i = 0; i < np; i++) pthread_join(pt[i], NULL);
    int sum = 0;
    printf("------------------------------------------------------------\n");
    for (int i = 0; i < nc; i++) {
        void *r;
        pthread_join(ct[i], &r);
        printf("Consumer %d consumed %ld items\n", i, (long)r);
        sum += (int)(long)r;
    }
    printf("Total produced = %d, Total consumed = %d\n", total_target, sum);

    bb_destroy(&bb);
    free(pt);
    free(ct);
    return 0;
}
