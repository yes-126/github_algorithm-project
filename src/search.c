/* search.c — 구현 표
 * 새 방식을 넣으려면 여기에 한 줄을 더한다. main.c와 테스트는 이 표만 훑는다. */
#include <stdlib.h>

#include "search.h"

void releaseTable(void *table)
{
    free(table);
}

const SearchAlgorithm SEARCH_ALGORITHMS[] = {
    {"naive", "O(nm)",   "0",              naiveTableBytes, naivePrepare, naiveSearch, releaseTable},
    {"kmp",   "O(n+m)",  "m*sizeof(size_t)", kmpTableBytes, kmpPrepare,   kmpSearch,   releaseTable},
    {"bmh",   "O(nm)",   "256*sizeof(size_t)", bmhTableBytes, bmhPrepare, bmhSearch,   releaseTable},
};

const size_t SEARCH_ALGORITHM_COUNT = sizeof SEARCH_ALGORITHMS / sizeof SEARCH_ALGORITHMS[0];
