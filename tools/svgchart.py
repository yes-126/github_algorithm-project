"""표준 모듈만으로 SVG 그래프를 그리는 작은 도구.

matplotlib 없이도 선 그래프와 묶음 막대 그래프 두 가지면 이 실험의 그림은
모두 그릴 수 있다. SVG는 텍스트라 GitHub에서 바로 보이고 diff도 읽힌다.
좌표는 SVG 관례대로 왼쪽 위가 (0, 0)이고 y는 아래로 자란다.
"""
import math

FONT = "'Noto Sans KR', 'Noto Sans CJK KR', 'Apple SD Gothic Neo', 'Malgun Gothic', sans-serif"
INK, MUTED, GRID, BG = "#24292f", "#6e7781", "#e1e4e8", "#ffffff"

# 알고리즘마다 색과 선 모양을 고정한다 (색약 안전 Okabe-Ito 팔레트 + 선 모양).
STYLE = {
    "naive": ("#0072B2", "none", "circle"),
    "kmp": ("#E69F00", "7 4", "square"),
    "bmh": ("#009E73", "2 3", "triangle"),
}
EXTRA = [("#CC79A7", "none", "circle"), ("#56B4E9", "7 4", "square"),
         ("#D55E00", "2 3", "triangle"), ("#999999", "4 2 1 2", "circle")]


def style(name, index):
    return STYLE.get(name, EXTRA[index % len(EXTRA)])


def esc(s):
    return str(s).replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def fmt(v):
    """눈금 라벨: 1.5K, 4M처럼 짧게."""
    a = abs(v)
    for lim, suf in ((1e9, "G"), (1e6, "M"), (1e3, "K")):
        if a >= lim:
            t = f"{v / lim:.1f}".rstrip("0").rstrip(".")
            return t + suf
    if a >= 10 or v == 0:
        return f"{v:.0f}"
    if a >= 1:
        return f"{v:.1f}".rstrip("0").rstrip(".")
    return f"{v:.2g}"


def nice_ticks(lo, hi, count=5):
    if hi <= lo:
        hi = lo + 1
    raw = (hi - lo) / count
    mag = 10 ** math.floor(math.log10(raw))
    step = next(k * mag for k in (1, 2, 2.5, 5, 10) if raw <= k * mag)
    start = math.floor(lo / step) * step
    ticks = []
    v = start
    while v <= hi + step * 0.5:
        ticks.append(round(v, 12))
        v += step
    return ticks


class Chart:
    def __init__(self, width=640, height=380, left=70, right=150, top=46, bottom=56):
        self.w, self.h = width, height
        self.l, self.r, self.t, self.b = left, right, top, bottom
        self.parts = []

    @property
    def pw(self):
        return self.w - self.l - self.r

    @property
    def ph(self):
        return self.h - self.t - self.b

    def add(self, s):
        self.parts.append(s)

    def text(self, x, y, s, size=12, anchor="middle", color=INK, weight="normal", rotate=None):
        tr = f' transform="rotate({rotate} {x:.1f} {y:.1f})"' if rotate else ""
        self.add(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" text-anchor="{anchor}" '
                 f'fill="{color}" font-weight="{weight}"{tr}>{esc(s)}</text>')

    def marker(self, x, y, shape, color):
        if shape == "square":
            self.add(f'<rect x="{x - 3.5:.1f}" y="{y - 3.5:.1f}" width="7" height="7" fill="{color}"/>')
        elif shape == "triangle":
            self.add(f'<polygon points="{x:.1f},{y - 4.5:.1f} {x - 4:.1f},{y + 3:.1f} {x + 4:.1f},{y + 3:.1f}" fill="{color}"/>')
        else:
            self.add(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="3.6" fill="{color}"/>')

    def save(self, path, title):
        head = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{self.w}" height="{self.h}" '
                f'viewBox="0 0 {self.w} {self.h}" font-family="{FONT}">'
                f'<rect width="100%" height="100%" fill="{BG}"/>')
        title_svg = (f'<text x="{self.l}" y="26" font-size="15" font-weight="bold" fill="{INK}">'
                     f'{esc(title)}</text>')
        with open(path, "w", encoding="utf-8") as f:
            f.write(head + title_svg + "\n".join(self.parts) + "</svg>\n")


def line_chart(path, title, xlabel, ylabel, series, logx=False, logy=False,
               xticks=None, xticklabels=None, ymin=None, notes=()):
    """series: [(이름, [(x, y), ...], {"dash": ..., "color": ..., "marker": False})]"""
    series = [s for s in series if s[1]]
    if not series:
        return False
    c = Chart()
    xs = [x for _, pts, _ in series for x, _ in pts]
    ys = [y for _, pts, _ in series for _, y in pts if y > 0 or not logy]
    fx = (lambda v: math.log2(v)) if logx else (lambda v: v)
    fy = (lambda v: math.log10(v)) if logy else (lambda v: v)
    x0, x1 = fx(min(xs)), fx(max(xs))
    if logy:
        y0 = math.floor(math.log10(min(ys)))
        y1 = math.ceil(math.log10(max(ys)))
        yt = [10 ** k for k in range(y0, y1 + 1)]
    else:
        lo = 0 if ymin is None else ymin
        yt = nice_ticks(lo, max(ys) * 1.05)
        y0, y1 = yt[0], yt[-1]
    px = lambda v: c.l + (fx(v) - x0) / ((x1 - x0) or 1) * c.pw
    py = lambda v: c.t + c.ph - (fy(v) - y0) / ((y1 - y0) or 1) * c.ph
    # 격자와 눈금
    for v in yt:
        y = py(v)
        c.add(f'<line x1="{c.l}" y1="{y:.1f}" x2="{c.l + c.pw}" y2="{y:.1f}" stroke="{GRID}"/>')
        c.text(c.l - 8, y + 4, fmt(v), 11, "end", MUTED)
    xt = xticks or sorted(set(xs))
    for i, v in enumerate(xt):
        x = px(v)
        c.add(f'<line x1="{x:.1f}" y1="{c.t}" x2="{x:.1f}" y2="{c.t + c.ph}" stroke="{GRID}"/>')
        lab = xticklabels[i] if xticklabels else fmt(v)
        c.text(x, c.t + c.ph + 18, lab, 11, "middle", MUTED)
    c.add(f'<rect x="{c.l}" y="{c.t}" width="{c.pw}" height="{c.ph}" fill="none" stroke="{MUTED}"/>')
    c.text(c.l + c.pw / 2, c.h - 14, xlabel, 12)
    c.text(18, c.t + c.ph / 2, ylabel, 12, rotate=-90)
    # 선
    ly = c.t + 8
    for i, (name, pts, opt) in enumerate(series):
        color, dash, shape = style(name, i)
        color = opt.get("color", color)
        dash = opt.get("dash", dash)
        pts = [(x, y) for x, y in pts if y > 0 or not logy]
        d = " ".join(f"{'M' if k == 0 else 'L'}{px(x):.1f},{py(y):.1f}" for k, (x, y) in enumerate(pts))
        c.add(f'<path d="{d}" fill="none" stroke="{color}" stroke-width="2.2" stroke-dasharray="{dash}"/>')
        if opt.get("marker", True):
            for x, y in pts:
                c.marker(px(x), py(y), shape, color)
        # 범례
        lx = c.l + c.pw + 14
        c.add(f'<line x1="{lx}" y1="{ly:.1f}" x2="{lx + 26}" y2="{ly:.1f}" stroke="{color}" '
              f'stroke-width="2.2" stroke-dasharray="{dash}"/>')
        if opt.get("marker", True):
            c.marker(lx + 13, ly, shape, color)
        c.text(lx + 32, ly + 4, opt.get("label", name), 11, "start")
        ly += 20
    for k, note in enumerate(notes):
        c.text(c.l + c.pw + 14, ly + 14 + 16 * k, note, 10, "start", MUTED)
    c.save(path, title)
    return True


def bar_chart(path, title, ylabel, groups, names, values, logy=False, labels=True, notes=()):
    """groups: x축 묶음 이름들, names: 묶음 안 막대 이름들, values[g][k]"""
    c = Chart()
    allv = [v for row in values for v in row if v > 0]
    if logy:
        y0 = math.floor(math.log10(min(allv)))
        y1 = math.ceil(math.log10(max(allv)))
        yt = [10 ** k for k in range(y0, y1 + 1)]
        fy = lambda v: (math.log10(v) - y0) / (y1 - y0)
    else:
        yt = nice_ticks(0, max(allv) * 1.08)
        y0, y1 = 0, yt[-1]
        fy = lambda v: v / y1
    py = lambda v: c.t + c.ph - fy(v) * c.ph
    for v in yt:
        y = py(v)
        c.add(f'<line x1="{c.l}" y1="{y:.1f}" x2="{c.l + c.pw}" y2="{y:.1f}" stroke="{GRID}"/>')
        c.text(c.l - 8, y + 4, fmt(v), 11, "end", MUTED)
    gw = c.pw / len(groups)
    bw = gw * 0.72 / len(names)
    for g, gname in enumerate(groups):
        gx = c.l + g * gw + gw * 0.14
        for k, name in enumerate(names):
            v = values[g][k]
            if v <= 0:
                continue
            color = style(name, k)[0]
            x = gx + k * bw
            y = py(v)
            c.add(f'<rect x="{x:.1f}" y="{y:.1f}" width="{bw - 2:.1f}" height="{c.t + c.ph - y:.1f}" fill="{color}"/>')
            if labels:
                c.text(x + bw / 2 - 1, y - 4, fmt(v), 9, "middle", INK)
        c.text(c.l + g * gw + gw / 2, c.t + c.ph + 18, gname, 11, "middle", INK)
    c.add(f'<rect x="{c.l}" y="{c.t}" width="{c.pw}" height="{c.ph}" fill="none" stroke="{MUTED}"/>')
    c.text(18, c.t + c.ph / 2, ylabel, 12, rotate=-90)
    ly = c.t + 8
    for k, name in enumerate(names):
        color = style(name, k)[0]
        lx = c.l + c.pw + 14
        c.add(f'<rect x="{lx}" y="{ly - 6:.1f}" width="14" height="12" fill="{color}"/>')
        c.text(lx + 20, ly + 4, name, 11, "start")
        ly += 20
    for k, note in enumerate(notes):
        c.text(c.l + c.pw + 14, ly + 14 + 16 * k, note, 10, "start", MUTED)
    c.save(path, title)
