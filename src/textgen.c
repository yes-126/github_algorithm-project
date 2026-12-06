/* textgen.c — 실험 입력 만들기. 모든 무작위는 시드 20261018에서 나온다. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "textgen.h"

static const char *const KIND_NAMES[TEXT_KIND_COUNT] = {"dna", "ecoli", "eng", "worstA", "worstB"};
static const char *const DNA_ALPHABET = "ACGT";
static const char *const ENG_ALPHABET = "abcdefghijklmnopqrstuvwxyz ";

uint64_t rngNext(uint64_t *state)
{
    uint64_t z = (*state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

const char *textKindName(TextKind kind)
{
    return KIND_NAMES[kind];
}

int textKindFromName(const char *name)
{
    for (int k = 0; k < TEXT_KIND_COUNT; k++) {
        if (strcmp(name, KIND_NAMES[k]) == 0) {
            return k;
        }
    }
    return -1;
}

static void fillRandom(unsigned char *buf, size_t len, const char *alphabet, uint64_t seed)
{
    size_t sigma = strlen(alphabet);
    uint64_t state = seed;
    for (size_t i = 0; i < len; i++) {
        buf[i] = (unsigned char)alphabet[rngNext(&state) % sigma];
    }
}

/* FASTA(머리줄 '>')든 한 줄짜리 ACGT 파일이든 읽어 A,C,G,T만 대문자로 남긴다. */
static size_t loadDna(const char *path, unsigned char *buf, size_t maxLen)
{
    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        return 0;
    }
    size_t len = 0;
    int c;
    int header = 0;
    while (len < maxLen && (c = fgetc(fp)) != EOF) {
        if (c == '>') {
            header = 1;
        } else if (c == '\n') {
            header = 0;
        } else if (!header) {
            c = toupper(c);
            if (c == 'A' || c == 'C' || c == 'G' || c == 'T') {
                buf[len++] = (unsigned char)c;
            }
        }
    }
    fclose(fp);
    return len;
}

int textBuild(Text *text, TextKind kind, size_t maxLen, const char *ecoliPath)
{
    text->kind = kind;
    text->name = KIND_NAMES[kind];
    text->data = malloc(maxLen + 1);
    text->len = 0;
    if (text->data == NULL) {
        return 0;
    }
    switch (kind) {
    case TEXT_DNA:
        text->alphabet = DNA_ALPHABET;
        fillRandom(text->data, maxLen, DNA_ALPHABET, EXPERIMENT_SEED);
        text->len = maxLen;
        break;
    case TEXT_ENG:
        text->alphabet = ENG_ALPHABET;
        fillRandom(text->data, maxLen, ENG_ALPHABET, EXPERIMENT_SEED + 1);
        text->len = maxLen;
        break;
    case TEXT_ECOLI:
        text->alphabet = DNA_ALPHABET;
        text->len = loadDna(ecoliPath, text->data, maxLen);
        break;
    case TEXT_WORST_A:
    case TEXT_WORST_B:
        text->alphabet = "ab";
        memset(text->data, 'a', maxLen);
        text->len = maxLen;
        break;
    default:
        break;
    }
    text->data[text->len] = '\0';
    return text->len > 0;
}

int textBuildAlphabet(Text *text, const char *alphabet, size_t len, uint64_t seed)
{
    text->kind = TEXT_ENG;         /* 무작위 텍스트로 다룬다 (패턴 20개) */
    text->name = "sigma";
    text->alphabet = alphabet;
    text->data = malloc(len + 1);
    text->len = 0;
    if (text->data == NULL) {
        return 0;
    }
    fillRandom(text->data, len, alphabet, seed);
    text->data[len] = '\0';
    text->len = len;
    return 1;
}

void textFree(Text *text)
{
    free(text->data);
    text->data = NULL;
    text->len = 0;
}

void patternsBuild(PatternSet *set, const Text *text, size_t n, size_t m)
{
    set->m = m;
    if (text->kind == TEXT_WORST_A || text->kind == TEXT_WORST_B) {
        /* 최악 입력은 패턴이 하나로 정해져 있다 */
        set->count = 1;
        memset(set->data[0], 'a', m);
        if (text->kind == TEXT_WORST_A) {
            set->data[0][m - 1] = 'b';      /* a^(m-1) b */
        } else {
            set->data[0][0] = 'b';          /* b a^(m-1) */
        }
        return;
    }
    uint64_t state = EXPERIMENT_SEED ^ ((uint64_t)text->kind << 56) ^ ((uint64_t)n << 16) ^ (uint64_t)m;
    size_t sigma = strlen(text->alphabet);
    set->count = PATTERNS_MAX;
    for (size_t p = 0; p < PATTERNS_CUT; p++) {          /* 텍스트에서 잘라 낸 것: 반드시 한 번 이상 나온다 */
        size_t pos = (size_t)(rngNext(&state) % (n - m + 1));
        memcpy(set->data[p], text->data + pos, m);
    }
    for (size_t p = PATTERNS_CUT; p < PATTERNS_MAX; p++) { /* 무작위: 대개 나오지 않는다 */
        for (size_t j = 0; j < m; j++) {
            set->data[p][j] = (unsigned char)text->alphabet[rngNext(&state) % sigma];
        }
    }
}
