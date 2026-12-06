/* kmp.c — 방식(2) KMP (Knuth–Morris–Pratt, 1977)
 *
 * pi[q] = P[0..q] 의 "접두사 = 접미사"인 가장 긴 진부분 문자열의 길이.
 * 틀렸을 때 지금까지 맞은 q글자 중 pi[q-1]글자는 이미 맞은 것이 확실하므로
 * 패턴만 옮기고 텍스트 포인터 i는 절대 뒤로 가지 않는다.
 *
 *   최악 시간  O(n + m)  (검색 비교는 2n 이하)
 *   전처리     O(m), 표 m × sizeof(size_t)
 *   예: P = ABABC  ->  pi = [0, 0, 1, 2, 0]
 */
#include <stdlib.h>

#include "search.h"

size_t kmpTableBytes(size_t m)
{
    return m * sizeof(size_t);
}

void *kmpPrepare(uchar *pattern, size_t m)
{
    if (m == 0) {
        return NULL;
    }
    size_t *pi = malloc(m * sizeof *pi);
    if (pi == NULL) {
        return NULL;
    }
    pi[0] = 0;
    size_t k = 0;                      /* 지금까지 맞은 접두사 길이 */
    for (size_t q = 1; q < m; q++) {
        while (k > 0 && pattern[k] != pattern[q]) {
            k = pi[k - 1];             /* 더 짧은 경계로 물러난다 */
        }
        if (pattern[k] == pattern[q]) {
            k++;
        }
        pi[q] = k;
    }
    return pi;
}

void kmpSearch(uchar *text, size_t n, uchar *pattern, size_t m,
               const void *table, MatchSink *sink, SearchStats *stats)
{
    (void)stats;
    if (m == 0 || m > n || table == NULL) {
        return;
    }
    const size_t *pi = table;
    size_t q = 0;                      /* 패턴에서 지금까지 맞은 글자 수 */
    for (size_t i = 0; i < n; i++) {   /* i는 앞으로만 간다 */
        for (;;) {
            COUNT_CMP(stats);
            if (pattern[q] == text[i]) {
                q++;
                break;
            }
            if (q == 0) {
                break;                 /* 맞은 것이 없으면 다음 글자로 */
            }
            q = pi[q - 1];             /* 패턴만 옮겨 같은 i와 다시 비교 */
        }
        if (q == m) {
            reportMatch(sink, i + 1 - m);
            q = pi[m - 1];             /* 겹치는 일치도 찾도록 */
        }
    }
}
