/* bmh.c — 방식(3) BMH (Boyer–Moore–Horspool, 1980)
 *
 * 창을 오른쪽 끝부터 비교하고, 창의 마지막 글자 c로 표 shift[c]를 찾아
 * 한 번에 여러 칸 건너뛴다.
 *   shift[c] = m - 1 - (P[0..m-2]에서 c가 마지막으로 나온 위치), 없으면 m
 *
 *   최악 시간  O(nm)   (T = a^n, P = b a^(m-1): 창마다 m번 비교, 1칸씩 이동)
 *   평균 시간  O(n/m)에 가까움 (알파벳이 크고 패턴이 길 때)
 *   전처리     O(m + 256), 표 256칸
 *   예: P = GATTACA  ->  A=2, C=1, G=6, T=3, 그 밖=7
 */
#include <stdlib.h>

#include "search.h"

size_t bmhTableBytes(size_t m)
{
    (void)m;
    return BMH_ALPHABET * sizeof(size_t);
}

void *bmhPrepare(uchar *pattern, size_t m)
{
    size_t *shift = malloc(BMH_ALPHABET * sizeof *shift);
    if (shift == NULL) {
        return NULL;
    }
    for (size_t c = 0; c < BMH_ALPHABET; c++) {
        shift[c] = m;                  /* 패턴에 없는 글자: 창 전체를 건너뛴다 */
    }
    for (size_t j = 0; j + 1 < m; j++) {   /* 마지막 글자는 넣지 않는다 */
        shift[pattern[j]] = m - 1 - j;
    }
    return shift;
}

void bmhSearch(uchar *text, size_t n, uchar *pattern, size_t m,
               const void *table, MatchSink *sink, SearchStats *stats)
{
    (void)stats;
    if (m == 0 || m > n || table == NULL) {
        return;
    }
    const size_t *shift = table;
    size_t s = 0;
    while (s + m <= n) {
        COUNT_WIN(stats);
        size_t j = m - 1;              /* 창의 오른쪽 끝부터 */
        for (;;) {
            COUNT_CMP(stats);
            if (text[s + j] != pattern[j]) {
                break;
            }
            if (j == 0) {
                reportMatch(sink, s);
                break;
            }
            j--;
        }
        s += shift[text[s + m - 1]];   /* 창의 마지막 글자로 이동 거리를 정한다 */
    }
}
