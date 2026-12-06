/* test_search.c — 세 방식이 "모든 위치"를 정확히 찾는지 확인한다 (표준 C만 사용)
 *
 * 1) 손으로 답을 아는 예제: 겹치는 일치, 처음·끝, m = 1, m = n, m > n, 일치 없음
 * 2) 중간 제출에 적은 표: KMP pi(ABABC), BMH shift(GATTACA)
 * 3) 최악 입력의 비교 횟수가 이론값과 같은지
 * 4) 무작위 텍스트 2,000개에서 memcmp로 찾은 정답과 위치 목록 전체를 비교
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "search.h"
#include "textgen.h"

static int checks = 0;
static int failures = 0;

static void check(int ok, const char *what, const char *algo)
{
    checks++;
    if (!ok) {
        failures++;
    }
    if (!ok) {
        printf("FAIL  %-6s %s\n", algo ? algo : "", what);
    }
}

/* 정답: 모든 시작 위치에서 memcmp */
static size_t reference(uchar *t, size_t n, uchar *p, size_t m, size_t *out, size_t cap)
{
    size_t count = 0;
    if (m == 0 || m > n) {
        return 0;
    }
    for (size_t s = 0; s + m <= n; s++) {
        if (memcmp(t + s, p, m) == 0) {
            if (count < cap) {
                out[count] = s;
            }
            count++;
        }
    }
    return count;
}

static int sameMatches(const SearchAlgorithm *alg, const char *text, const char *pattern)
{
    size_t n = strlen(text), m = strlen(pattern);
    size_t expect[256], got[256];
    size_t want = reference((uchar *)text, n, (uchar *)pattern, m, expect, 256);
    void *table = alg->prepare((uchar *)pattern, m);
    MatchSink sink = {0, 0, got, 256};
    SearchStats st = {0, 0};
    alg->search((uchar *)text, n, (uchar *)pattern, m, table, &sink, &st);
    alg->release(table);
    if (sink.count != want) {
        return 0;
    }
    for (size_t i = 0; i < want && i < 256; i++) {
        if (got[i] != expect[i]) {
            return 0;
        }
    }
    return 1;
}

static void handCases(void)
{
    static const struct { const char *text, *pattern, *what; } CASES[] = {
        {"ACGTACGTACGT", "ACGT", "여러 번 나옴 (0, 4, 8)"},
        {"AAAAAA", "AAA", "겹치는 일치 (0, 1, 2, 3)"},
        {"ABABABAB", "ABAB", "겹치는 일치 (0, 2, 4)"},
        {"GATTACA", "GATTACA", "m = n"},
        {"GATTACA", "A", "m = 1"},
        {"GAT", "GATTACA", "m > n이면 없음"},
        {"ACGTACGT", "TTT", "일치 없음"},
        {"TTTACG", "ACG", "맨 끝에서 일치"},
        {"ACGTTT", "ACG", "맨 앞에서 일치"},
        {"ABABDABACDABABCABAB", "ABABCABAB", "KMP 교과서 예제"},
        {"aaaaaaaaab", "aaab", "최악 A 꼴"},
        {"baaaaaaaaa", "baaa", "최악 B 꼴"},
    };
    for (size_t a = 0; a < SEARCH_ALGORITHM_COUNT; a++) {
        for (size_t c = 0; c < sizeof CASES / sizeof CASES[0]; c++) {
            check(sameMatches(&SEARCH_ALGORITHMS[a], CASES[c].text, CASES[c].pattern),
                  CASES[c].what, SEARCH_ALGORITHMS[a].name);
        }
    }
}

static void tableCases(void)
{
    size_t *pi = kmpPrepare((uchar *)"ABABC", 5);
    size_t want[5] = {0, 0, 1, 2, 0};
    check(pi != NULL && memcmp(pi, want, sizeof want) == 0, "KMP pi(ABABC) = [0, 0, 1, 2, 0]", "kmp");
    free(pi);

    size_t *shift = bmhPrepare((uchar *)"GATTACA", 7);
    check(shift['A'] == 2 && shift['C'] == 1 && shift['G'] == 6 && shift['T'] == 3 && shift['X'] == 7,
          "BMH shift(GATTACA): A=2 C=1 G=6 T=3 그 밖=7", "bmh");
    free(shift);
}

static unsigned long long countCompares(const SearchAlgorithm *alg, const char *text, const char *pattern)
{
    size_t n = strlen(text), m = strlen(pattern);
    void *table = alg->prepare((uchar *)pattern, m);
    MatchSink sink = {0, 0, NULL, 0};
    SearchStats st = {0, 0};
    alg->search((uchar *)text, n, (uchar *)pattern, m, table, &sink, &st);
    alg->release(table);
    return st.compares;
}

static void worstCases(void)
{
#ifndef NO_COUNT
    enum { N = 1000, M = 10 };
    char text[N + 1], patA[M + 1], patB[M + 1];
    memset(text, 'a', N);
    text[N] = '\0';
    memset(patA, 'a', M);
    patA[M - 1] = 'b';
    patA[M] = '\0';
    memset(patB, 'a', M);
    patB[0] = 'b';
    patB[M] = '\0';
    unsigned long long windows = N - M + 1;
    check(countCompares(&SEARCH_ALGORITHMS[0], text, patA) == windows * M, "최악 A에서 Naive 비교 = (n-m+1)·m", "naive");
    check(countCompares(&SEARCH_ALGORITHMS[2], text, patB) == windows * M, "최악 B에서 BMH 비교 = (n-m+1)·m", "bmh");
    check(countCompares(&SEARCH_ALGORITHMS[2], text, patA) == windows, "최악 A에서 BMH 비교 = 창 수", "bmh");
    check(countCompares(&SEARCH_ALGORITHMS[0], text, patB) == windows, "최악 B에서 Naive 비교 = 창 수", "naive");
    check(countCompares(&SEARCH_ALGORITHMS[1], text, patA) <= 2ULL * N, "최악 A에서 KMP 비교 <= 2n", "kmp");
    check(countCompares(&SEARCH_ALGORITHMS[1], text, patB) <= 2ULL * N, "최악 B에서 KMP 비교 <= 2n", "kmp");
#endif
}

static void randomCases(void)
{
    static const char *const ALPHABETS[] = {"AC", "ACGT", "abcdefghijklmnopqrstuvwxyz "};
    uint64_t state = EXPERIMENT_SEED;
    int okAll[8] = {1, 1, 1, 1, 1, 1, 1, 1};
    for (int trial = 0; trial < 2000; trial++) {
        const char *alpha = ALPHABETS[trial % 3];
        size_t sigma = strlen(alpha);
        size_t n = 1 + rngNext(&state) % 200;
        size_t m = 1 + rngNext(&state) % 12;
        char text[256], pattern[32];
        for (size_t i = 0; i < n; i++) {
            text[i] = alpha[rngNext(&state) % sigma];
        }
        text[n] = '\0';
        if (m <= n && rngNext(&state) % 2) {        /* 절반은 텍스트에서 잘라 낸다 */
            size_t pos = rngNext(&state) % (n - m + 1);
            memcpy(pattern, text + pos, m);
        } else {
            for (size_t j = 0; j < m; j++) {
                pattern[j] = alpha[rngNext(&state) % sigma];
            }
        }
        pattern[m] = '\0';
        for (size_t a = 0; a < SEARCH_ALGORITHM_COUNT; a++) {
            okAll[a] &= sameMatches(&SEARCH_ALGORITHMS[a], text, pattern);
        }
    }
    for (size_t a = 0; a < SEARCH_ALGORITHM_COUNT; a++) {
        check(okAll[a], "무작위 2,000개: 위치 목록이 memcmp 정답과 같음", SEARCH_ALGORITHMS[a].name);
    }
}

static void group(const char *what, void (*fn)(void))
{
    int before = failures;
    int beforeChecks = checks;
    fn();
    printf("%s  (%2d checks)  %s\n", failures == before ? "ok  " : "FAIL", checks - beforeChecks, what);
}

int main(void)
{
    group("손으로 만든 예제 12개 x 3방식", handCases);
    group("중간 제출의 표 (KMP pi, BMH shift)", tableCases);
    group("최악 입력의 비교 횟수 = 이론값", worstCases);
    group("무작위 2,000개 x 3방식, memcmp 정답과 비교", randomCases);
    printf("\n%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
