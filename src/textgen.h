/* textgen.h — 실험 입력(텍스트 5종과 패턴)을 만든다
 *
 * 텍스트 5종 (중간 제출의 실험 설계)
 *   dna     합성 DNA: A,C,G,T 균등 무작위 (σ = 4), 시드 고정
 *   ecoli   실제 DNA: 대장균 K-12 MG1655 (NC_000913.3), data/ecoli.txt
 *   eng     합성 영문: a–z와 공백 균등 무작위 (σ = 27), 시드 고정
 *   worstA  T = a^n, P = a^(m-1) b   (Naive 최악)
 *   worstB  T = a^n, P = b a^(m-1)   (BMH 최악)
 * 크기 n이 다른 텍스트는 가장 큰 텍스트의 앞부분(접두사)을 쓴다.
 */
#ifndef TEXTGEN_H
#define TEXTGEN_H

#include <stddef.h>
#include <stdint.h>

#define EXPERIMENT_SEED 20261018ULL
#define PATTERNS_CUT 10            /* 텍스트에서 잘라 낸 패턴 */
#define PATTERNS_RANDOM 10         /* 알파벳에서 무작위로 만든 패턴 */
#define PATTERNS_MAX (PATTERNS_CUT + PATTERNS_RANDOM)
#define PATTERN_MAX_LEN 4096

typedef enum { TEXT_DNA, TEXT_ECOLI, TEXT_ENG, TEXT_WORST_A, TEXT_WORST_B, TEXT_KIND_COUNT } TextKind;

typedef struct Text {
    TextKind kind;
    const char *name;
    const char *alphabet;          /* 무작위 패턴에 쓰는 글자들 */
    unsigned char *data;
    size_t len;
} Text;

typedef struct PatternSet {
    size_t count;
    size_t m;
    unsigned char data[PATTERNS_MAX][PATTERN_MAX_LEN];
} PatternSet;

uint64_t rngNext(uint64_t *state);              /* splitmix64 */
const char *textKindName(TextKind kind);
int textKindFromName(const char *name);         /* 없으면 -1 */

/* maxLen 글자짜리 텍스트를 만든다. ecoli는 path에서 읽는다. 실패하면 0. */
int textBuild(Text *text, TextKind kind, size_t maxLen, const char *ecoliPath);
/* 알파벳 크기 실험용: alphabet의 글자로 균등 무작위 텍스트를 만든다. */
int textBuildAlphabet(Text *text, const char *alphabet, size_t len, uint64_t seed);
void textFree(Text *text);

/* 텍스트 앞 n글자에서 길이 m인 패턴들을 만든다. 시드는 (종류, n, m)으로 고정. */
void patternsBuild(PatternSet *set, const Text *text, size_t n, size_t m);

#endif
