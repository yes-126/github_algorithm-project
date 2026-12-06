# 빌드 · 테스트 · 실험을 한 단어로 돌리기 위한 Makefile.
# 컨테이너 안에서 실행한다 (Codespaces 터미널, 또는 docker compose exec lab bash).
#
#   make run      요약 표 (n = 2^20, m = 16, 텍스트 다섯 가지)
#   make test     유닛 테스트 (세 방식이 모든 위치를 정확히 찾는지)
#   make data     실제 DNA(대장균 NC_000913.3)를 받아 data/ecoli.txt로 저장
#   make bench    전체 실험 → results/counts.csv, results/times.csv (수 분)
#   make quick    작은 실험 (n = 2^16, 2^18) — 동작 확인용
#   make charts   results/*.csv로 그래프(SVG)를 report/figs/ 아래에 그린다
#   make clean    빌드 산출물 정리
#
# 실행 파일은 `*.out`으로 만든다. .gitignore가 그것만 걸러낸다.

CC ?= gcc
CFLAGS ?= -std=c17 -Wall -Wextra -O2
DEBUGFLAGS ?= -std=c17 -Wall -Wextra -g -O0
LDLIBS = -lm

# 검색 구현과 측정 도구 (main.c 제외)
LIB_SRC = src/naive.c src/kmp.c src/bmh.c src/search.c src/textgen.c src/bench.c
HDRS = src/search.h src/textgen.h src/bench.h

.PHONY: all run test data bench quick charts debug clean

all: test

run: src/main.out
	@./src/main.out

test: tests/test_search.out
	@./tests/test_search.out

data:
	@python3 tools/fetch_ecoli.py

# 비교 횟수는 카운터 빌드로, 시간은 카운터를 끈 빌드(-DNO_COUNT)로 잰다.
bench: src/main.out src/main_nocount.out
	@mkdir -p results
	./src/main.out --counts > results/counts.csv
	./src/main_nocount.out --times > results/times.csv
	./src/main.out --sigma > results/sigma_counts.csv
	./src/main_nocount.out --sigma > results/sigma_times.csv
	@echo "-> results/counts.csv, results/times.csv, results/sigma_*.csv"

quick: src/main.out src/main_nocount.out
	@mkdir -p results
	./src/main.out --counts --sizes 16,18 > results/counts_quick.csv
	./src/main_nocount.out --times --sizes 16,18 > results/times_quick.csv
	@echo "-> results/counts_quick.csv, results/times_quick.csv"

# 그래프는 표준 모듈만 쓰는 tools/plot.py가 SVG로 직접 그린다 (외부 라이브러리 없음).
charts:
	@python3 tools/plot.py

debug: src/main.debug.out

src/main.out: src/main.c $(LIB_SRC) $(HDRS)
	$(CC) $(CFLAGS) -Isrc -o $@ src/main.c $(LIB_SRC) $(LDLIBS)

src/main_nocount.out: src/main.c $(LIB_SRC) $(HDRS)
	$(CC) $(CFLAGS) -DNO_COUNT -Isrc -o $@ src/main.c $(LIB_SRC) $(LDLIBS)

tests/test_search.out: tests/test_search.c $(LIB_SRC) $(HDRS)
	$(CC) $(CFLAGS) -Isrc -o $@ tests/test_search.c $(LIB_SRC) $(LDLIBS)

# 파일 하나를 그 자리에서 빌드한다 (Code Runner의 ▶ 버튼, F5 디버그가 부른다).
# 같은 폴더의 .c를 함께 링크한다. src에는 main이 하나뿐이다.
%.out: %.c
	$(CC) $(CFLAGS) -I$(@D) -o $@ $(wildcard $(@D)/*.c) $(LDLIBS)

%.debug.out: %.c
	$(CC) $(DEBUGFLAGS) -I$(@D) -o $@ $(wildcard $(@D)/*.c) $(LDLIBS)

clean:
	rm -f src/*.out tests/*.out
	rm -rf tools/__pycache__
