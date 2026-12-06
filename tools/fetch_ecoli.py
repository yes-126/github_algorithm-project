"""실제 DNA(대장균 K-12 MG1655, NCBI NC_000913.3)를 받아 data/ecoli.txt로 저장한다.

    python3 tools/fetch_ecoli.py                     # NCBI에서 받기 (인터넷 필요)
    python3 tools/fetch_ecoli.py --from sequence.fasta   # 이미 받은 FASTA를 변환

저장 형식: 머리줄과 줄바꿈을 뺀 A, C, G, T만 한 줄로 (약 4.64 MB).
표준 모듈만 쓴다.
"""
import hashlib
import sys
import urllib.request
from pathlib import Path

URL = ("https://eutils.ncbi.nlm.nih.gov/entrez/eutils/efetch.fcgi"
       "?db=nuccore&id=NC_000913.3&rettype=fasta&retmode=text")
OUT = Path(__file__).resolve().parent.parent / "data" / "ecoli.txt"
EXPECTED_LEN = 4641652          # NC_000913.3의 길이 (bp)


def clean(fasta_text):
    seq = []
    for line in fasta_text.splitlines():
        if line.startswith(">"):
            continue
        seq.append(line.strip().upper())
    joined = "".join(seq)
    return "".join(c for c in joined if c in "ACGT")


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "--from":
        text = Path(sys.argv[2]).read_text()
        source = sys.argv[2]
    else:
        print("downloading", URL)
        with urllib.request.urlopen(URL, timeout=120) as resp:
            text = resp.read().decode("ascii")
        source = "NCBI efetch"
    seq = clean(text)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(seq + "\n")
    counts = {c: seq.count(c) for c in "ACGT"}
    print(f"{source} -> {OUT.relative_to(OUT.parent.parent)}")
    print(f"length {len(seq):,} bp (expected {EXPECTED_LEN:,})")
    print("composition", "  ".join(f"{c} {counts[c] / len(seq):.3f}" for c in "ACGT"))
    print("sha256", hashlib.sha256(seq.encode()).hexdigest()[:16])
    if len(seq) != EXPECTED_LEN:
        print("주의: 길이가 NC_000913.3과 다릅니다.", file=sys.stderr)


if __name__ == "__main__":
    main()
