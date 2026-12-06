/* bench.h — 측정 도구 (비교 기준 ①②③)
 *
 *   ① 비교 횟수: 카운터 빌드(main.out)에서 SearchStats로 센다. 기계와 무관.
 *   ② 시간: 카운터를 끈 빌드(main_nocount.out, -DNO_COUNT)에서
 *            clock_gettime(CLOCK_MONOTONIC)으로 검색 함수만 잰다.
 *            워밍업 1회 + 측정 11회의 중앙값. 전처리 시간도 따로 잰다.
 *   ③ 메모리: 전처리 표의 크기 (tableBytes).
 */
#ifndef BENCH_H
#define BENCH_H

#include <stddef.h>

#include "search.h"

#define BENCH_REPS 11              /* 측정 횟수 (워밍업 1회는 따로) */
#define BENCH_MIN_NS 1.0e6         /* 한 번 잰 시간이 1 ms보다 짧으면 여러 번 묶어 잰다 */

double nowNs(void);
double medianOf(double *values, size_t count);

/* 검색 한 번에 드는 시간의 중앙값(ns). batch에는 한 번 잴 때 묶은 횟수를 돌려준다. */
double measureSearch(const SearchAlgorithm *alg, uchar *text, size_t n,
                     uchar *pattern, size_t m, const void *table, size_t *batch);

/* 전처리(표 만들기) 한 번의 시간 중앙값(ns). */
double measurePrepare(const SearchAlgorithm *alg, uchar *pattern, size_t m);

/* 컴파일러가 검색 호출을 지우지 못하게 결과를 여기에 흘려보낸다. */
extern volatile size_t benchSink;

#endif
