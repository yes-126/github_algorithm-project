/* bench.c — 시간 측정 */
#define _POSIX_C_SOURCE 199309L
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "bench.h"

volatile size_t benchSink = 0;

double nowNs(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
}

static int cmpDouble(const void *a, const void *b)
{
    double x = *(const double *)a;
    double y = *(const double *)b;
    return (x > y) - (x < y);
}

double medianOf(double *values, size_t count)
{
    qsort(values, count, sizeof *values, cmpDouble);
    return count % 2 ? values[count / 2] : (values[count / 2 - 1] + values[count / 2]) / 2.0;
}

static double timeBatch(const SearchAlgorithm *alg, uchar *text, size_t n,
                        uchar *pattern, size_t m, const void *table, size_t batch)
{
    SearchStats stats;
    double start = nowNs();
    for (size_t b = 0; b < batch; b++) {
        MatchSink sink = {0, 0, NULL, 0};
        memset(&stats, 0, sizeof stats);
        alg->search(text, n, pattern, m, table, &sink, &stats);
        benchSink += sink.count;
    }
    return nowNs() - start;
}

double measureSearch(const SearchAlgorithm *alg, uchar *text, size_t n,
                     uchar *pattern, size_t m, const void *table, size_t *batch)
{
    /* 워밍업 1회: 캐시를 데우고, 한 번에 걸리는 시간을 본다 */
    double warm = timeBatch(alg, text, n, pattern, m, table, 1);
    size_t k = 1;
    if (warm < BENCH_MIN_NS) {
        k = (size_t)(BENCH_MIN_NS / (warm > 1.0 ? warm : 1.0)) + 1;
        if (k > 100000) {
            k = 100000;
        }
    }
    double samples[BENCH_REPS];
    for (size_t r = 0; r < BENCH_REPS; r++) {
        samples[r] = timeBatch(alg, text, n, pattern, m, table, k) / (double)k;
    }
    if (batch != NULL) {
        *batch = k;
    }
    return medianOf(samples, BENCH_REPS);
}

double measurePrepare(const SearchAlgorithm *alg, uchar *pattern, size_t m)
{
    enum { INNER = 200 };          /* 전처리는 아주 짧아서 200번씩 묶어 잰다 */
    double samples[BENCH_REPS];
    void *table = alg->prepare(pattern, m);   /* 워밍업 */
    alg->release(table);
    for (size_t r = 0; r < BENCH_REPS; r++) {
        double start = nowNs();
        for (int i = 0; i < INNER; i++) {
            void *t = alg->prepare(pattern, m);
            benchSink += (size_t)(t != NULL);
            alg->release(t);
        }
        samples[r] = (nowNs() - start) / INNER;
    }
    return medianOf(samples, BENCH_REPS);
}
