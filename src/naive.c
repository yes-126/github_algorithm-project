/* naive.c — 방식(1) Naive (Brute Force)
 *
 * 가능한 시작 위치 s = 0, 1, ..., n-m 마다 패턴을 왼쪽부터 한 글자씩 대 본다.
 * 틀리면 한 칸만 밀고 처음부터 다시 비교한다.
 *
 *   최악 시간  O(nm)   (T = a^n, P = a^(m-1) b: 창마다 m번 비교)
 *   평균 시간  O(n)    (무작위 텍스트: 창 하나에 평균 σ/(σ-1)번)
 *   전처리     없음, 추가 메모리 0
 */
#include "search.h"

void *naivePrepare(uchar *pattern, size_t m)
{
    (void)pattern;
    (void)m;
    return NULL;                       /* 표가 없다 */
}

size_t naiveTableBytes(size_t m)
{
    (void)m;
    return 0;
}

void naiveSearch(uchar *text, size_t n, uchar *pattern, size_t m,
                 const void *table, MatchSink *sink, SearchStats *stats)
{
    (void)table;
    (void)stats;                       /* NO_COUNT 빌드에서 쓰이지 않는다 */
    if (m == 0 || m > n) {
        return;
    }
    for (size_t s = 0; s + m <= n; s++) {
        COUNT_WIN(stats);
        size_t j = 0;
        while (j < m) {
            COUNT_CMP(stats);
            if (text[s + j] != pattern[j]) {
                break;                 /* 틀리면 이 창은 끝, 한 칸 민다 */
            }
            j++;
        }
        if (j == m) {
            reportMatch(sink, s);
        }
    }
}
