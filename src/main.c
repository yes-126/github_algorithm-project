/* main.c — DNA 염기 서열에서 패턴 찾기: Naive · KMP · BMH 비교
 *
 *   ./src/main.out                    한눈에 보는 요약 표 (n = 2^20, m = 16)
 *   ./src/main.out --counts           비교 횟수 실험 → CSV (카운터 빌드에서)
 *   ./src/main_nocount.out --times    시간 실험 → CSV (카운터를 끈 빌드에서)
 *   ./src/main.out --sigma            알파벳 크기 실험 (σ = 2..27, n = 2^22, m = 16)
 *                                     카운터 빌드는 비교 횟수, nocount 빌드는 시간을 낸다
 *
 * 옵션
 *   --texts dna,ecoli,eng,worstA,worstB   텍스트 종류 (기본: 다섯 모두)
 *   --sizes 16,18,20,22                   n = 2^k (기본값)
 *   --ms 4,8,16,32,64,128,256             패턴 길이 (기본값)
 *   --ecoli data/ecoli.txt                실제 DNA 파일 (FASTA도 됨)
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bench.h"
#include "search.h"
#include "textgen.h"

#define MAX_LIST 16

typedef struct Options {
    int mode;                      /* 0 요약, 1 counts, 2 times, 3 sigma */
    int texts[TEXT_KIND_COUNT];
    size_t textCount;
    size_t sizes[MAX_LIST];
    size_t sizeCount;
    size_t ms[MAX_LIST];
    size_t mCount;
    const char *ecoliPath;
} Options;

static PatternSet patterns;        /* 80 KB라 스택 대신 전역에 둔다 */

static size_t parseList(const char *arg, size_t *out, int pow2)
{
    size_t count = 0;
    char buf[256];
    snprintf(buf, sizeof buf, "%s", arg);
    for (char *tok = strtok(buf, ","); tok != NULL && count < MAX_LIST; tok = strtok(NULL, ",")) {
        size_t v = (size_t)strtoull(tok, NULL, 10);
        out[count++] = pow2 ? ((size_t)1 << v) : v;
    }
    return count;
}

static void parseArgs(int argc, char **argv, Options *opt)
{
    opt->mode = 0;
    opt->textCount = TEXT_KIND_COUNT;
    for (int k = 0; k < TEXT_KIND_COUNT; k++) {
        opt->texts[k] = k;
    }
    opt->sizeCount = parseList("16,18,20,22", opt->sizes, 1);
    opt->mCount = parseList("4,8,16,32,64,128,256", opt->ms, 0);
    opt->ecoliPath = "data/ecoli.txt";
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--counts") == 0) {
            opt->mode = 1;
        } else if (strcmp(argv[i], "--times") == 0) {
            opt->mode = 2;
        } else if (strcmp(argv[i], "--sigma") == 0) {
            opt->mode = 3;
        } else if (strcmp(argv[i], "--sizes") == 0 && i + 1 < argc) {
            opt->sizeCount = parseList(argv[++i], opt->sizes, 1);
        } else if (strcmp(argv[i], "--ms") == 0 && i + 1 < argc) {
            opt->mCount = parseList(argv[++i], opt->ms, 0);
        } else if (strcmp(argv[i], "--ecoli") == 0 && i + 1 < argc) {
            opt->ecoliPath = argv[++i];
        } else if (strcmp(argv[i], "--texts") == 0 && i + 1 < argc) {
            char buf[256];
            snprintf(buf, sizeof buf, "%s", argv[++i]);
            opt->textCount = 0;
            for (char *tok = strtok(buf, ","); tok != NULL; tok = strtok(NULL, ",")) {
                int k = textKindFromName(tok);
                if (k < 0) {
                    fprintf(stderr, "모르는 텍스트 종류: %s\n", tok);
                    exit(2);
                }
                opt->texts[opt->textCount++] = k;
            }
        } else {
            fprintf(stderr, "모르는 옵션: %s\n", argv[i]);
            exit(2);
        }
    }
}

/* 한글은 화면에서 두 칸을 차지하므로 바이트 수가 아니라 보이는 폭으로 맞춘다 */
static void printCell(const char *s, int width, int right)
{
    int shown = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p < 0x80) {
            shown += 1;
        } else if (*p >= 0xC0) {
            shown += 2;                /* UTF-8 첫 바이트 = 한 글자 (한글 2칸) */
        }
    }
    int pad = width > shown ? width - shown : 0;
    printf("%*s%s%*s", right ? pad : 0, "", s, right ? 0 : pad, "");
}

static size_t maxOf(const size_t *v, size_t count)
{
    size_t best = 0;
    for (size_t i = 0; i < count; i++) {
        if (v[i] > best) {
            best = v[i];
        }
    }
    return best;
}

/* 텍스트 앞 n글자의 글자 빈도 */
static void letterFreq(uchar *text, size_t n, double freq[256])
{
    size_t cnt[256] = {0};
    for (size_t i = 0; i < n; i++) {
        cnt[text[i]]++;
    }
    for (int c = 0; c < 256; c++) {
        freq[c] = (double)cnt[c] / (double)n;
    }
}

/* 세 방식이 같은 위치를 찾았는지 확인하며 비교 횟수를 센다 (기준 ①) */
static void runCounts(const Options *opt)
{
    size_t maxN = maxOf(opt->sizes, opt->sizeCount);
    printf("text,n,m,algo,patterns,compares,windows,matches,cmp_per_char,avg_shift,pred_shift,pred_cpw,table_bytes\n");
    for (size_t t = 0; t < opt->textCount; t++) {
        Text text;
        if (!textBuild(&text, (TextKind)opt->texts[t], maxN, opt->ecoliPath)) {
            fprintf(stderr, "[skip] %s: 텍스트를 만들 수 없음 (%s)\n", textKindName((TextKind)opt->texts[t]), opt->ecoliPath);
            textFree(&text);
            continue;
        }
        for (size_t si = 0; si < opt->sizeCount; si++) {
            size_t n = opt->sizes[si];
            if (n > text.len) {
                fprintf(stderr, "[skip] %s: n = %zu > 길이 %zu\n", text.name, n, text.len);
                continue;
            }
            double freq[256];
            letterFreq(text.data, n, freq);
            double q = 0.0;                    /* 무작위 두 글자가 같을 확률 */
            for (int c = 0; c < 256; c++) {
                q += freq[c] * freq[c];
            }
            for (size_t mi = 0; mi < opt->mCount; mi++) {
                size_t m = opt->ms[mi];
                patternsBuild(&patterns, &text, n, m);
                /* BMH 예상 이동 거리 E[shift] = Σ f(c)·shift[c]. 창 수는 n / E[shift]에 비례하므로
                 * 여러 패턴의 평균 창 수와 맞추려면 E[shift]를 조화평균으로 모아야 한다. */
                double sumCmp[8] = {0}, sumWin[8] = {0}, sumMatch[8] = {0}, sumPred = 0.0;
                for (size_t p = 0; p < patterns.count; p++) {
                    uchar *pat = patterns.data[p];
                    size_t refCount = 0;
                    uint64_t refSum = 0;
                    for (size_t a = 0; a < SEARCH_ALGORITHM_COUNT; a++) {
                        const SearchAlgorithm *alg = &SEARCH_ALGORITHMS[a];
                        void *table = alg->prepare(pat, m);
                        SearchStats st = {0, 0};
                        MatchSink sink = {0, 0, NULL, 0};
                        alg->search(text.data, n, pat, m, table, &sink, &st);
                        if (a == 2 && table != NULL) {   /* BMH: 빈도로 예상한 평균 이동 거리 */
                            const size_t *shift = table;
                            double e = 0.0;
                            for (int c = 0; c < 256; c++) {
                                e += freq[c] * (double)shift[c];
                            }
                            sumPred += (e > 0.0) ? 1.0 / e : 0.0;   /* 조화평균으로 모은다 (아래 설명) */
                        }
                        alg->release(table);
                        if (a == 0) {
                            refCount = sink.count;
                            refSum = sink.posSum;
                        } else if (sink.count != refCount || sink.posSum != refSum) {
                            fprintf(stderr, "결과 불일치! %s n=%zu m=%zu pattern %zu: %s\n",
                                    text.name, n, m, p, alg->name);
                            exit(1);
                        }
                        sumCmp[a] += (double)st.compares;
                        sumWin[a] += (double)st.windows;
                        sumMatch[a] += (double)sink.count;
                    }
                }
                double np = (double)patterns.count;
                double predCpw = (q < 1.0) ? (1.0 - pow(q, (double)m)) / (1.0 - q) : (double)m;
                for (size_t a = 0; a < SEARCH_ALGORITHM_COUNT; a++) {
                    const SearchAlgorithm *alg = &SEARCH_ALGORITHMS[a];
                    double cmp = sumCmp[a] / np;
                    double win = sumWin[a] / np;
                    double avgShift = (a == 2 && win > 0) ? (double)(n - m + 1) / win : 0.0;
                    printf("%s,%zu,%zu,%s,%zu,%.1f,%.1f,%.2f,%.4f,%.3f,%.3f,%.4f,%zu\n",
                           text.name, n, m, alg->name, patterns.count, cmp, win, sumMatch[a] / np,
                           cmp / (double)n, avgShift, a == 2 && sumPred > 0 ? np / sumPred : 0.0,
                           a == 0 ? predCpw : 0.0, alg->tableBytes(m));
                }
                fflush(stdout);
            }
        }
        textFree(&text);
    }
}

/* 시간 실험 (기준 ②). -DNO_COUNT 빌드로 돌린다. */
static void runTimes(const Options *opt)
{
#ifndef NO_COUNT
    fprintf(stderr, "주의: 카운터가 켜진 빌드입니다. 시간은 main_nocount.out으로 재세요.\n");
#endif
    size_t maxN = maxOf(opt->sizes, opt->sizeCount);
    printf("text,n,m,algo,patterns,search_ns,prep_ns,ns_per_char,batch,table_bytes\n");
    for (size_t t = 0; t < opt->textCount; t++) {
        Text text;
        if (!textBuild(&text, (TextKind)opt->texts[t], maxN, opt->ecoliPath)) {
            fprintf(stderr, "[skip] %s: 텍스트를 만들 수 없음 (%s)\n", textKindName((TextKind)opt->texts[t]), opt->ecoliPath);
            textFree(&text);
            continue;
        }
        for (size_t si = 0; si < opt->sizeCount; si++) {
            size_t n = opt->sizes[si];
            if (n > text.len) {
                continue;
            }
            for (size_t mi = 0; mi < opt->mCount; mi++) {
                size_t m = opt->ms[mi];
                patternsBuild(&patterns, &text, n, m);
                for (size_t a = 0; a < SEARCH_ALGORITHM_COUNT; a++) {
                    const SearchAlgorithm *alg = &SEARCH_ALGORITHMS[a];
                    double sumSearch = 0.0, sumPrep = 0.0;
                    size_t maxBatch = 0;
                    for (size_t p = 0; p < patterns.count; p++) {
                        uchar *pat = patterns.data[p];
                        void *table = alg->prepare(pat, m);
                        size_t batch = 1;
                        sumSearch += measureSearch(alg, text.data, n, pat, m, table, &batch);
                        alg->release(table);
                        sumPrep += measurePrepare(alg, pat, m);
                        if (batch > maxBatch) {
                            maxBatch = batch;
                        }
                    }
                    double np = (double)patterns.count;
                    printf("%s,%zu,%zu,%s,%zu,%.1f,%.1f,%.4f,%zu,%zu\n", text.name, n, m, alg->name,
                           patterns.count, sumSearch / np, sumPrep / np, sumSearch / np / (double)n,
                           maxBatch, alg->tableBytes(m));
                    fflush(stdout);
                }
                fprintf(stderr, "  %-6s n=2^%-2d m=%-3zu done\n", text.name, (int)log2((double)n), m);
            }
        }
        textFree(&text);
    }
}

/* 알파벳 크기 실험 (기준 ④): 같은 생성기에서 σ만 바꾼다. n = 2^22, m = 16 */
static void runSigma(void)
{
    static const char LETTERS[] = "abcdefghijklmnopqrstuvwxyz ";
    static const size_t SIGMAS[] = {2, 3, 4, 6, 8, 12, 16, 20, 27};
    const size_t n = (size_t)1 << 22;
    const size_t m = 16;
    char alphabet[32];
#ifdef NO_COUNT
    printf("sigma,algo,patterns,search_ns,ns_per_char\n");
#else
    printf("sigma,algo,patterns,compares,cmp_per_char,avg_shift\n");
#endif
    for (size_t k = 0; k < sizeof SIGMAS / sizeof SIGMAS[0]; k++) {
        size_t sigma = SIGMAS[k];
        memcpy(alphabet, LETTERS, sigma);
        alphabet[sigma] = '\0';
        Text text;
        if (!textBuildAlphabet(&text, alphabet, n, EXPERIMENT_SEED + 100 + sigma)) {
            exit(1);
        }
        patternsBuild(&patterns, &text, n, m);
        for (size_t a = 0; a < SEARCH_ALGORITHM_COUNT; a++) {
            const SearchAlgorithm *alg = &SEARCH_ALGORITHMS[a];
            double sum = 0.0, win = 0.0;
            for (size_t p = 0; p < patterns.count; p++) {
                void *table = alg->prepare(patterns.data[p], m);
#ifdef NO_COUNT
                sum += measureSearch(alg, text.data, n, patterns.data[p], m, table, NULL);
#else
                SearchStats st = {0, 0};
                MatchSink sink = {0, 0, NULL, 0};
                alg->search(text.data, n, patterns.data[p], m, table, &sink, &st);
                sum += (double)st.compares;
                win += (double)st.windows;
#endif
                alg->release(table);
            }
            double np = (double)patterns.count;
#ifdef NO_COUNT
            (void)win;
            printf("%zu,%s,%zu,%.1f,%.4f\n", sigma, alg->name, patterns.count, sum / np, sum / np / (double)n);
#else
            printf("%zu,%s,%zu,%.1f,%.4f,%.3f\n", sigma, alg->name, patterns.count, sum / np, sum / np / (double)n,
                   (a == 2 && win > 0) ? (double)(n - m + 1) / (win / np) : 0.0);
#endif
            fflush(stdout);
        }
        textFree(&text);
    }
}

/* 인자 없이 돌리면: n = 2^20, m = 16에서 다섯 텍스트의 요약 표 */
static void runSummary(const Options *opt)
{
    const size_t n = (size_t)1 << 20;
    const size_t m = 16;
    printf("=== DNA 염기 서열에서 패턴 찾기: Naive · KMP · BMH ===\n");
    printf("n = %zu (2^20), m = %zu, 텍스트마다 패턴 20개(최악 입력은 1개) 평균\n\n", n, m);
    for (int k = 0; k < TEXT_KIND_COUNT; k++) {
        Text text;
        if (!textBuild(&text, (TextKind)k, n, opt->ecoliPath) || text.len < n) {
            printf("[%s] 건너뜀: %s 이 없습니다 (make data)\n\n", textKindName((TextKind)k), opt->ecoliPath);
            textFree(&text);
            continue;
        }
        patternsBuild(&patterns, &text, n, m);
        printf("[%s]\n", text.name);
        printCell("방식", 6, 0);
        printCell("비교 횟수", 15, 1);
        printCell("비교/n", 11, 1);
        printCell("일치", 11, 1);
        printCell("검색(ms)", 13, 1);
        printCell("표(B)", 11, 1);
        printf("\n");
        printf("--------------------------------------------------------------------\n");
        for (size_t a = 0; a < SEARCH_ALGORITHM_COUNT; a++) {
            const SearchAlgorithm *alg = &SEARCH_ALGORITHMS[a];
            double cmp = 0.0, match = 0.0, ns = 0.0;
            for (size_t p = 0; p < patterns.count; p++) {
                void *table = alg->prepare(patterns.data[p], m);
                SearchStats st = {0, 0};
                MatchSink sink = {0, 0, NULL, 0};
                double start = nowNs();
                alg->search(text.data, n, patterns.data[p], m, table, &sink, &st);
                ns += nowNs() - start;
                alg->release(table);
                cmp += (double)st.compares;
                match += (double)sink.count;
            }
            double np = (double)patterns.count;
            printf("%-6s %14.0f %10.3f %10.2f %12.3f %10zu\n", alg->name, cmp / np, cmp / np / (double)n,
                   match / np, ns / np / 1e6, alg->tableBytes(m));
        }
        printf("\n");
        textFree(&text);
    }
    printf("(시간은 카운터가 켜진 빌드에서 한 번씩 잰 참고값입니다. 정식 측정은 make bench)\n");
}

int main(int argc, char **argv)
{
    Options opt;
    parseArgs(argc, argv, &opt);
    if (opt.mode == 1) {
        runCounts(&opt);
    } else if (opt.mode == 2) {
        runTimes(&opt);
    } else if (opt.mode == 3) {
        runSigma();
    } else {
        runSummary(&opt);
    }
    return 0;
}
