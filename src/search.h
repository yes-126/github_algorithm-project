/* search.h — 문자열 검색 세 방식이 함께 쓰는 인터페이스
 *
 * 문제: 길이 n인 텍스트 T에서 길이 m인 패턴 P가 나타나는 모든 위치를 찾는다.
 *
 * 세 방식(Naive, KMP, BMH)은 모두 같은 모양의 함수 두 개로 나뉜다.
 *   prepare : 패턴만 보고 표를 만든다 (전처리). Naive는 표가 없다.
 *   search  : 텍스트를 훑으며 일치 위치를 sink에 알린다.
 * 전처리와 검색을 나눈 것은 두 시간을 따로 재기 위해서다 (비교 기준 ②).
 */
#ifndef SEARCH_H
#define SEARCH_H

#include <stddef.h>
#include <stdint.h>

/* 비교 기준 ①: 텍스트–패턴 문자 비교 횟수.
 * NO_COUNT로 빌드하면 카운터가 사라져 시간 측정에 계측 비용이 섞이지 않는다. */
typedef struct SearchStats {
    uint64_t compares;   /* T[i]와 P[j]를 비교한 횟수 */
    uint64_t windows;    /* 패턴을 맞대 본 창(시작 위치)의 수. KMP는 0 */
} SearchStats;

#ifdef NO_COUNT
#define COUNT_CMP(st) ((void)0)
#define COUNT_WIN(st) ((void)0)
#else
#define COUNT_CMP(st) ((st)->compares++)
#define COUNT_WIN(st) ((st)->windows++)
#endif

/* 일치 위치를 받는 곳. 위치를 모두 저장하지 않고 개수와 합만 모은다.
 * 세 방식의 결과가 같은지는 (count, posSum)으로 확인하고,
 * 테스트에서는 list에 위치를 직접 받아 하나하나 비교한다. */
typedef struct MatchSink {
    size_t count;
    uint64_t posSum;
    size_t *list;        /* NULL이면 저장하지 않는다 */
    size_t cap;
} MatchSink;

static inline void reportMatch(MatchSink *sink, size_t pos)
{
    if (sink->list != NULL && sink->count < sink->cap) {
        sink->list[sink->count] = pos;
    }
    sink->count++;
    sink->posSum += pos;
}

typedef const unsigned char uchar;

typedef struct SearchAlgorithm {
    const char *name;
    const char *timeComplexity;    /* 최악 검색 시간 */
    const char *spaceComplexity;   /* 전처리 표의 크기 */
    size_t (*tableBytes)(size_t m);                      /* 비교 기준 ③ */
    void *(*prepare)(uchar *pattern, size_t m);
    void (*search)(uchar *text, size_t n, uchar *pattern, size_t m,
                   const void *table, MatchSink *sink, SearchStats *stats);
    void (*release)(void *table);
} SearchAlgorithm;

/* naive.c */
void *naivePrepare(uchar *pattern, size_t m);
void naiveSearch(uchar *text, size_t n, uchar *pattern, size_t m,
                 const void *table, MatchSink *sink, SearchStats *stats);
size_t naiveTableBytes(size_t m);

/* kmp.c */
void *kmpPrepare(uchar *pattern, size_t m);
void kmpSearch(uchar *text, size_t n, uchar *pattern, size_t m,
               const void *table, MatchSink *sink, SearchStats *stats);
size_t kmpTableBytes(size_t m);

/* bmh.c */
#define BMH_ALPHABET 256
void *bmhPrepare(uchar *pattern, size_t m);
void bmhSearch(uchar *text, size_t n, uchar *pattern, size_t m,
               const void *table, MatchSink *sink, SearchStats *stats);
size_t bmhTableBytes(size_t m);

/* search.c: 구현 표. 부르는 쪽은 이 표만 훑는다. */
extern const SearchAlgorithm SEARCH_ALGORITHMS[];
extern const size_t SEARCH_ALGORITHM_COUNT;
void releaseTable(void *table);

#endif
