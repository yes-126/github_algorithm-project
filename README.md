# DNA 염기 서열에서 패턴 찾기 — Naive · KMP · BMH 비교

2026-2 **고급알고리즘**(SIT2001-01) 개인프로젝트 · 2026193101 유은서

길이 n인 텍스트(DNA 염기 서열)에서 길이 m인 패턴이 나오는 **모든 위치**를
찾는 세 방식을 C로 구현하고, 같은 입력·같은 조건에서 비교 횟수, 시간,
메모리, 입력에 따른 변화를 잰다.

- 보고서: [report/REPORT.pdf](report/REPORT.pdf) (원본 [report/REPORT.md](report/REPORT.md))
- 측정값 원본: [results/](results/) · 그래프: [report/figs/](report/figs/)
- 실습 환경: [lec-algorithm/algorithm-env](https://github.com/lec-algorithm/algorithm-env) template

| 방식 | 파일 | 최악 시간 | 전처리 표 |
| --- | --- | --- | --- |
| Naive (Brute Force) | [`src/naive.c`](src/naive.c) | O(nm) | 없음 |
| KMP (1977) | [`src/kmp.c`](src/kmp.c) | O(n + m) | m × 8 B |
| BMH (1980) | [`src/bmh.c`](src/bmh.c) | O(nm) | 256 × 8 B |

## 돌려 보기

Codespaces(또는 `docker compose exec lab bash`) 터미널에서 저장소 맨 위
폴더에 있다고 가정한다. 컴파일러와 Python은 컨테이너에 들어 있고, 외부
라이브러리는 쓰지 않는다.

```sh
make test      # 1. 세 방식이 모든 위치를 정확히 찾는지 (47 checks)
make data      # 2. 실제 DNA(대장균 NC_000913.3)를 받아 data/ecoli.txt로 저장
make run       # 3. 요약 표 (n = 2^20, m = 16, 텍스트 다섯 가지)
make bench     # 4. 전체 실험 → results/*.csv  (약 15–20분)
make charts    # 5. 그래프 → report/figs/*.svg, 요약 표 → results/summary.md
```

- `data/ecoli.txt`는 저장소에 이미 들어 있다. `make data`는 그것을 NCBI에서
  다시 받을 때 쓴다. 인터넷이 안 되면 NCBI 페이지에서 FASTA를 받아
  `python3 tools/fetch_ecoli.py --from sequence.fasta`로 변환한다.
- 빨리 동작만 확인하려면 `make quick` (n = 2^16, 2^18만, 수십 초).
- 시간은 기계마다 다르다. 비교 횟수와 이동 거리는 시드가 고정되어 있어
  어디서 돌려도 `results/counts.csv`와 같은 값이 나온다.

### `make test` 결과

```console
ok    (36 checks)  손으로 만든 예제 12개 x 3방식
ok    ( 2 checks)  중간 제출의 표 (KMP pi, BMH shift)
ok    ( 6 checks)  최악 입력의 비교 횟수 = 이론값
ok    ( 3 checks)  무작위 2,000개 x 3방식, memcmp 정답과 비교

47 checks, 0 failures
```

### 직접 골라 돌리기

```sh
./src/main.out --counts --texts dna,eng --sizes 20 --ms 8,64      # 비교 횟수 CSV
./src/main_nocount.out --times --texts worstA --sizes 18,20       # 시간 CSV
./src/main.out --sigma            # 알파벳 크기 σ = 2..27 (비교 횟수)
./src/main_nocount.out --sigma    # 알파벳 크기 σ = 2..27 (시간)
```

| 옵션 | 뜻 | 기본값 |
| --- | --- | --- |
| `--texts` | `dna`, `ecoli`, `eng`, `worstA`, `worstB` 중 고르기 | 다섯 모두 |
| `--sizes` | n = 2^k의 k 목록 | `16,18,20,22` |
| `--ms` | 패턴 길이 m 목록 | `4,8,16,32,64,128,256` |
| `--ecoli` | 실제 DNA 파일 (FASTA도 됨) | `data/ecoli.txt` |

## 실험 설계 (중간 제출과 같음)

| 항목 | 값 |
| --- | --- |
| 텍스트 5종 | 합성 DNA(σ=4) · 실제 DNA(대장균 K-12 MG1655) · 합성 영문(a–z와 공백, σ=27) · 최악 A(T=aⁿ, P=aᵐ⁻¹b) · 최악 B(T=aⁿ, P=baᵐ⁻¹) |
| n | 2¹⁶, 2¹⁸, 2²⁰, 2²² (긴 텍스트의 앞부분) |
| m | 4, 8, 16, 32, 64, 128, 256 |
| 패턴 | 조합마다 20개(텍스트에서 잘라 낸 것 10 + 무작위 10)의 평균. 최악 입력은 정해진 1개 |
| 반복 | 워밍업 1회 + 측정 11회 → 중앙값. 1 ms보다 짧으면 여러 번 묶어 재고 나눔 |
| 시드 | 20261018 |
| 비교 횟수 | 카운터 빌드 `src/main.out` |
| 시간 | 카운터를 뺀 빌드 `src/main_nocount.out` (`-DNO_COUNT`), `clock_gettime(CLOCK_MONOTONIC)` |

## 저장소 구조

```plaintext
.
├── Makefile                 # run · test · data · bench · quick · charts · clean
├── src/
│   ├── search.h · search.c  # 공통 인터페이스(SearchAlgorithm)와 구현 표
│   ├── naive.c              # 방식(1) Naive
│   ├── kmp.c                # 방식(2) KMP
│   ├── bmh.c                # 방식(3) BMH
│   ├── textgen.h · textgen.c# 텍스트 5종과 패턴 만들기 (시드 고정)
│   ├── bench.h · bench.c    # 시간 측정 (중앙값, 묶어 재기)
│   └── main.c               # 요약 표 · --counts · --times · --sigma
├── tests/test_search.c      # 유닛 테스트 (표준 C만)
├── tools/
│   ├── fetch_ecoli.py       # 실제 DNA 받기·변환 (표준 모듈만)
│   ├── plot.py              # CSV → 그래프·요약 표
│   └── svgchart.py          # SVG 그래프 도구 (matplotlib 없이)
├── data/ecoli.txt           # 대장균 유전체 4,641,652 bp (NCBI NC_000913.3, 공개)
├── results/                 # counts.csv · times.csv · sigma_*.csv · summary.md · repeat/
└── report/                  # REPORT.md · REPORT.pdf · figs/*.svg
```

## 측정 환경

결과 CSV는 아래 환경에서 만들었다. 다른 기계에서는 시간의 절대값이 달라지지만
방식 사이의 비율과 경향을 보면 된다.

- Linux x86-64 가상 머신, Intel Xeon 2.3 GHz, 2코어, gcc 13.3, `-std=c17 -O2`
- 한 번에 실험 하나만 돌렸다 (다른 측정과 겹치지 않게).
- 다른 기계(Xeon 2.1 GHz)에서 먼저 잰 시간은 `results/repeat/`에 있다 (보고서 5.7절).

## 정리

```sh
make clean
```
