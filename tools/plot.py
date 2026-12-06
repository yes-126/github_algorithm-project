"""results/*.csv로 보고서의 그래프(SVG)와 요약 표(Markdown)를 만든다.

    python3 tools/plot.py            # make charts 와 같다

입력  results/counts.csv  (./src/main.out --counts)
      results/times.csv   (./src/main_nocount.out --times)
출력  report/figs/*.svg, results/summary.md
표준 모듈만 쓴다.
"""
import csv
import os
import sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import svgchart as sc  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RES = os.path.join(ROOT, "results")
FIG = os.path.join(ROOT, "report", "figs")
ALGOS = ["naive", "kmp", "bmh"]
TEXT_LABEL = {"dna": "합성 DNA (σ=4)", "ecoli": "실제 DNA, 대장균 (σ=4)", "eng": "합성 영문 (σ=27)",
              "worstA": "최악 A: T=aⁿ, P=aᵐ⁻¹b", "worstB": "최악 B: T=aⁿ, P=baᵐ⁻¹"}
MS = [4, 8, 16, 32, 64, 128, 256]
NMAX = 1 << 22


def load(name):
    path = os.path.join(RES, name)
    if not os.path.exists(path):
        return []
    with open(path, encoding="utf-8") as f:
        rows = list(csv.DictReader(f))
    for r in rows:
        for k, v in r.items():
            if k not in ("text", "algo"):
                r[k] = float(v)
    return rows


def index(rows):
    return {(r["text"], int(r["n"]), int(r["m"]), r["algo"]): r for r in rows}


def texts_in(rows):
    seen = []
    for r in rows:
        if r["text"] not in seen:
            seen.append(r["text"])
    return seen


def fig(name):
    return os.path.join(FIG, name)


def main():
    os.makedirs(FIG, exist_ok=True)
    counts, times = load("counts.csv"), load("times.csv")
    if not counts:
        sys.exit("results/counts.csv가 없습니다. make bench를 먼저 돌리세요.")
    C, T = index(counts), index(times)
    texts = texts_in(counts)
    made = []

    # 1. 비교 횟수 / n  vs  m   (텍스트마다)
    for t in texts:
        series = [(a, [(m, C[(t, NMAX, m, a)]["cmp_per_char"]) for m in MS if (t, NMAX, m, a) in C], {})
                  for a in ALGOS]
        logy = t.startswith("worst")
        sc.line_chart(fig(f"cmp_vs_m_{t}.svg"), f"글자당 비교 횟수 — {TEXT_LABEL[t]}, n = 2²²",
                      "패턴 길이 m", "비교 횟수 / n", series, logx=True, logy=logy)
        made.append(f"cmp_vs_m_{t}.svg")

    # 2. 검색 시간 (ns/글자)  vs  m
    for t in texts:
        if not T:
            break
        series = [(a, [(m, T[(t, NMAX, m, a)]["ns_per_char"]) for m in MS if (t, NMAX, m, a) in T], {})
                  for a in ALGOS]
        sc.line_chart(fig(f"time_vs_m_{t}.svg"), f"글자당 검색 시간 — {TEXT_LABEL[t]}, n = 2²²",
                      "패턴 길이 m", "검색 시간 (ns / 글자)", series, logx=True, logy=t.startswith("worst"))
        made.append(f"time_vs_m_{t}.svg")

    # 3. 검색 시간 vs n (m = 16): 선형인가
    sizes = sorted({int(r["n"]) for r in times}) if times else []
    for t in texts:
        if not T or t.startswith("worst"):
            continue
        series = [(a, [(n, T[(t, n, 16, a)]["search_ns"] / 1e6) for n in sizes if (t, n, 16, a) in T], {})
                  for a in ALGOS]
        sc.line_chart(fig(f"time_vs_n_{t}.svg"), f"텍스트 길이에 따른 검색 시간 — {TEXT_LABEL[t]}, m = 16",
                      "텍스트 길이 n", "검색 시간 (ms)", series, logx=True, logy=True,
                      xticks=sizes, xticklabels=[f"2^{n.bit_length() - 1}" for n in sizes])
        made.append(f"time_vs_n_{t}.svg")

    # 4. BMH 평균 이동 거리: 실측 vs 예상, 알파벳 크기별
    series = []
    for t in [x for x in ("dna", "ecoli", "eng") if x in texts]:
        meas = [(m, C[(t, NMAX, m, "bmh")]["avg_shift"]) for m in MS if (t, NMAX, m, "bmh") in C]
        pred = [(m, C[(t, NMAX, m, "bmh")]["pred_shift"]) for m in MS if (t, NMAX, m, "bmh") in C]
        color = {"dna": "#CC79A7", "ecoli": "#D55E00", "eng": "#0072B2"}[t]
        series.append((t, meas, {"label": f"{t} 실측", "color": color, "dash": "none"}))
        series.append((t + "_pred", pred, {"label": f"{t} 예상", "color": color, "dash": "3 3", "marker": False}))
    series.append(("m", [(m, m) for m in MS], {"label": "이동 상한 m", "color": "#999999", "dash": "1 4", "marker": False}))
    sc.line_chart(fig("bmh_shift.svg"), "BMH 창 하나당 평균 이동 거리 (n = 2²²)",
                  "패턴 길이 m", "평균 이동 (칸)", series, logx=True, logy=True)
    made.append("bmh_shift.svg")

    # 5. 비교 한 번에 드는 시간 (ns): 횟수와 시간이 어긋나는 곳
    if T:
        groups = [t for t in texts]
        vals = []
        for t in groups:
            row = []
            for a in ALGOS:
                k = (t, NMAX, 16, a)
                row.append(T[k]["search_ns"] / C[k]["compares"] if k in T and k in C and C[k]["compares"] else 0)
            vals.append(row)
        sc.bar_chart(fig("ns_per_compare.svg"), "비교 1회당 시간 (n = 2²², m = 16)", "ns / 비교",
                     groups, ALGOS, vals)
        made.append("ns_per_compare.svg")

    # 6. 전처리 시간 vs m (합성 DNA)
    if T and ("dna", NMAX, 4, "kmp") in T:
        series = [(a, [(m, T[("dna", NMAX, m, a)]["prep_ns"]) for m in MS if ("dna", NMAX, m, a) in T], {}) for a in ("kmp", "bmh")]
        sc.line_chart(fig("prep_vs_m.svg"), "전처리(표 만들기) 시간 — 합성 DNA",
                      "패턴 길이 m", "전처리 시간 (ns)", series, logx=True, logy=True)
        made.append("prep_vs_m.svg")

    # 7. 메모리: 전처리 표의 크기
    series = [(a, [(m, max(C[(texts[0], NMAX, m, a)]["table_bytes"], 0.5)) for m in MS], {}) for a in ALGOS]
    sc.line_chart(fig("memory.svg"), "전처리 표의 크기 (Naive는 0 B)", "패턴 길이 m", "바이트",
                  [s for s in series if s[0] != "naive"], logx=True, logy=True)
    made.append("memory.svg")

    # 8. 최악 입력: 비교 횟수 비교 막대 (m = 256)
    if "worstA" in texts:
        groups = ["worstA", "worstB"]
        vals = [[C[(g, NMAX, 256, a)]["cmp_per_char"] for a in ALGOS] for g in groups]
        sc.bar_chart(fig("worst_bar.svg"), "최악 입력의 글자당 비교 횟수 (n = 2²², m = 256)", "비교 횟수 / n",
                     ["최악 A (aᵐ⁻¹b)", "최악 B (baᵐ⁻¹)"], ALGOS, vals, logy=True)
        made.append("worst_bar.svg")

    # 9. 알파벳 크기 σ 실험 (n = 2^22, m = 16)
    sig_c, sig_t = load("sigma_counts.csv"), load("sigma_times.csv")
    if sig_c:
        sigmas = sorted({int(r["sigma"]) for r in sig_c})
        SC = {(int(r["sigma"]), r["algo"]): r for r in sig_c}
        series = [(a, [(s_, SC[(s_, a)]["cmp_per_char"]) for s_ in sigmas], {}) for a in ALGOS]
        series.append(("theory", [(s_, s_ / (s_ - 1)) for s_ in sigmas],
                       {"label": "naive 이론 σ/(σ-1)", "color": "#999999", "dash": "3 3", "marker": False}))
        sc.line_chart(fig("sigma_cmp.svg"), "알파벳 크기 σ에 따른 글자당 비교 횟수 (n = 2²², m = 16)",
                      "알파벳 크기 σ", "비교 횟수 / n", series, logx=True, xticks=sigmas)
        made.append("sigma_cmp.svg")
        if sig_t:
            ST = {(int(r["sigma"]), r["algo"]): r for r in sig_t}
            series = [(a, [(s_, ST[(s_, a)]["ns_per_char"]) for s_ in sigmas], {}) for a in ALGOS]
            sc.line_chart(fig("sigma_time.svg"), "알파벳 크기 σ에 따른 글자당 검색 시간 (n = 2²², m = 16)",
                          "알파벳 크기 σ", "검색 시간 (ns / 글자)", series, logx=True, xticks=sigmas)
            made.append("sigma_time.svg")
            series = [(a, [(s_, ST[(s_, a)]["search_ns"] / SC[(s_, a)]["compares"]) for s_ in sigmas], {})
                      for a in ALGOS]
            sc.line_chart(fig("sigma_ns_per_cmp.svg"), "비교 1회당 시간: σ가 작을수록 비싸다 (n = 2²², m = 16)",
                          "알파벳 크기 σ", "ns / 비교", series, logx=True, xticks=sigmas)
            made.append("sigma_ns_per_cmp.svg")

    write_summary(C, T, texts)
    print("그래프", len(made), "개 -> report/figs/")
    print("요약 표 -> results/summary.md")


def write_summary(C, T, texts):
    out = []
    out.append("# 실험 요약 (tools/plot.py가 만든 표)\n")
    for t in texts:
        out.append(f"\n## {TEXT_LABEL[t]} — n = 2^22\n")
        out.append("| m | naive 비교/n | kmp 비교/n | bmh 비교/n | naive ns/글자 | kmp ns/글자 | bmh ns/글자 |")
        out.append("|---:|---:|---:|---:|---:|---:|---:|")
        for m in MS:
            cmpv = [C.get((t, NMAX, m, a), {}).get("cmp_per_char", float("nan")) for a in ALGOS]
            tv = [T.get((t, NMAX, m, a), {}).get("ns_per_char", float("nan")) for a in ALGOS] if T else [float("nan")] * 3
            out.append(f"| {m} | " + " | ".join(f"{v:.3f}" for v in cmpv) + " | " + " | ".join(f"{v:.3f}" for v in tv) + " |")
    if T:
        out.append("\n## 검색 시간 (ms), m = 16\n")
        sizes = sorted({k[1] for k in T})
        out.append("| text | algo | " + " | ".join(f"2^{n.bit_length() - 1}" for n in sizes) + " |")
        out.append("|---|---|" + "---:|" * len(sizes))
        for t in texts:
            for a in ALGOS:
                vals = [T.get((t, n, 16, a), {}).get("search_ns", float("nan")) / 1e6 for n in sizes]
                out.append(f"| {t} | {a} | " + " | ".join(f"{v:.3f}" for v in vals) + " |")
    with open(os.path.join(RES, "summary.md"), "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")


if __name__ == "__main__":
    main()
