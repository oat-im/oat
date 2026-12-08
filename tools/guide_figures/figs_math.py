"""Figures for the Signal math guide. The curves are computed here the way the chapters'
programs compute them (the same tones, sizes and scaling as oat::math), so a figure and the
output printed next to it agree. The analyzer's screenshots are taken from the real program."""
import cmath
import math
import random

from . import term
from .lib import Figure, n

TAU = 2 * math.pi
WINDOW_MEAN = {"none": 1.0, "hann": 0.5}


# ----------------------------------------------------------------- the maths

def fft(x):
    """The forward transform of a power-of-two number of values, by recursion."""
    count = len(x)
    if count == 1:
        return list(x)
    even, odd = fft(x[0::2]), fft(x[1::2])
    out = [0j] * count
    for k in range(count // 2):
        t = cmath.exp(-1j * TAU * k / count) * odd[k]
        out[k] = even[k] + t
        out[k + count // 2] = even[k] - t
    return out


def window_at(window, i, count):
    return 1.0 if window == "none" else 0.5 - 0.5 * math.cos(TAU * i / count)


def spectrum(samples, window="none"):
    """What oat::math::spectrum returns: n / 2 magnitudes, a sine of amplitude 1 reading 1."""
    count = len(samples)
    bins = fft([s * window_at(window, i, count) for i, s in enumerate(samples)])
    out = [abs(b) * 2 / (count * WINDOW_MEAN[window]) for b in bins[:count // 2]]
    out[0] *= 0.5
    return out


def decibels(m, floor=-120.0):
    return max(20 * math.log10(m), floor) if m > 0 else floor


def to_level(m, floor):
    return min(1 - decibels(m, floor) / floor, 1)


def log_bands(mags, rate, lo, hi, count):
    """oat::math::log_bands: the largest bin of each band, or between two bins for a thin band."""
    bin_hz = rate / (2 * len(mags))
    octaves = math.log2(hi / lo)
    out = []
    for b in range(count):
        a = lo * 2 ** (octaves * b / count) / bin_hz
        z = lo * 2 ** (octaves * (b + 1) / count) / bin_hz
        if a >= len(mags):
            out.append(0.0)
        elif z - a < 1:
            centre = (a + z) / 2
            i = int(centre)
            nxt = mags[i + 1] if i + 1 < len(mags) else mags[i]
            out.append(mags[i] + (nxt - mags[i]) * (centre - i))
        else:
            out.append(max(mags[int(a):min(math.ceil(z), len(mags))]))
    return out


# ----------------------------------------------------------------- drawing

def caption(f, y, number, sentence):
    """The line under an animated figure that says what this step shows."""
    chip = f.chip(40, y - 23, str(number), "accent", 16, filled=True)
    return chip + f.text(chip.right + 12, y, sentence, 18, "ink")


def path(f, pts, color="ink", width=2.5, fill=None, opacity=None, dashed=False, close=False, fill_opacity=None):
    d = "M" + " L".join(f"{n(x)},{n(y)}" for x, y in pts) + ("Z" if close else "")
    extra = ""
    if opacity is not None:
        extra += f' opacity="{opacity}"'
    if fill_opacity is not None:
        extra += f' fill-opacity="{fill_opacity}"'
    if dashed:
        extra += ' stroke-dasharray="6 5"'
    return (f'<path d="{d}" {f._cls(fill=fill, stroke=color)} stroke-width="{n(width)}" stroke-linejoin="round" '
            f'stroke-linecap="round"{extra}/>')


def line(f, x0, y0, x1, y1, color="line", width=1.5, dashed=False, opacity=None):
    extra = ' stroke-dasharray="5 5"' if dashed else ""
    if opacity is not None:
        extra += f' opacity="{opacity}"'
    return (f'<line x1="{n(x0)}" y1="{n(y0)}" x2="{n(x1)}" y2="{n(y1)}" {f._cls(stroke=color)} '
            f'stroke-width="{n(width)}"{extra}/>')


def dot(f, x, y, r=4, color="ink", stroke=None, width=1.5):
    attrs = f._cls(fill=color, stroke=stroke) if stroke else f._cls(fill=color)
    extra = f' stroke-width="{n(width)}"' if stroke else ""
    return f'<circle cx="{n(x)}" cy="{n(y)}" r="{n(r)}" {attrs}{extra}/>'


def bar(f, x, y, w, h, color, opacity=None, r=2):
    extra = f' opacity="{opacity}"' if opacity is not None else ""
    return f'<rect x="{n(x)}" y="{n(y)}" width="{n(w)}" height="{n(max(h, 0))}" rx="{n(r)}" {f._cls(fill=color)}{extra}/>'


def plot_area(f, x, y, w, h):
    return f.rect(x, y, w, h, fill="panel", stroke="line", width=1.5, r=8)


# ----------------------------------------------------------------- chapter 1

def wave_spectrum():
    f = Figure("math-wave-spectrum", 960, 618, "A wave of samples is the sum of a loud 500 Hz tone and a quiet "
               "1250 Hz tone; its spectrum shows one bar for each")
    seconds = 3.6
    f.add(f.text(40, 54, "From samples to a spectrum", 26, weight=700),
          f.text(920, 52, "8,000 samples a second", 16, "tx2", anchor="end"))
    left, right = 80, 920

    # The wave: the first 64 samples, 8 milliseconds.
    mid, scale, count = 196, 62, 64
    f.add(f.text(left, 96, "the samples: 8 milliseconds of sound", 16, "tx2"),
          plot_area(f, left - 20, 108, right - left + 40, 176),
          line(f, left, mid, right, mid, "tx3", 1.5))
    for value, label in ((1, "1"), (0, "0"), (-1, "-1")):
        f.add(f.text(left - 30, mid - value * scale + 6, label, 16, "tx3", "mono", anchor="end"))

    def x_at(i):
        return left + (right - left) * i / count

    def curve(parts):
        return [(x_at(k / 6), mid - scale * sum(a * math.sin(TAU * hz * k / 6 / 8000) for a, hz in parts))
                for k in range(count * 6 + 1)]

    both = ((0.8, 500), (0.3, 1250))
    dots = "".join(dot(f, x_at(i), mid - scale * sum(a * math.sin(TAU * hz * i / 8000) for a, hz in both), 4,
                       "ink", "panel") for i in range(count + 1))
    fast = f.chip(0, 72, "0.3 at 1250 Hz", "sky")
    fast = f.group(fast, transform=f"translate({n(right - 4 - fast.w)},0)")
    slow = f.chip(0, 72, "0.8 at 500 Hz", "peach")
    slow = f.group(slow, transform=f"translate({n(right - 190 - slow.w)},0)")

    # The spectrum: 0 to 4000 Hz.
    base, top = 500, 370
    f.add(f.text(left, 334, "the spectrum: how much of each frequency", 16, "tx2"),
          plot_area(f, left - 20, 346, right - left + 40, base - 346 + 12))
    for value in (0.5, 1.0):
        y = base - (base - top) * value
        f.add(line(f, left, y, right, y, "line", 1.5, True),
              f.text(left - 30, y + 6, f"{value:.1f}", 16, "tx3", "mono", anchor="end"))
    f.add(line(f, left, base, right, base, "tx3", 1.5))

    def hz_x(hz):
        return left + (right - left) * hz / 4000

    for hz in range(0, 4001, 500):
        f.add(line(f, hz_x(hz), base, hz_x(hz), base + 6, "tx3", 1.5),
              f.text(hz_x(hz), base + 30, f"{hz} Hz" if hz == 4000 else str(hz), 16, "tx3", "mono",
                     anchor="end" if hz == 4000 else "middle"))
    bars = ""
    for (a, hz), colour in zip(both, ("peach", "sky")):
        height = (base - top) * a
        bars += bar(f, hz_x(hz) - 10, base - height, 20, height, colour)
        bars += f.text(hz_x(hz), base - height - 10, f"{a:.2f}", 16, "ink", "mono", 600, "middle")

    items = [
        (path(f, curve(both), "ink", 2.5), 0, 1),
        (dots, 0, 1),
        (path(f, curve(both), "tx3", 2, opacity=0.5, dashed=True), 1, 3),
        (path(f, curve(both[:1]), "peach", 3) + path(f, curve(both[1:]), "sky", 2.5) + slow + fast, 1, 3),
        (bars, 2, 3),
    ]
    sentences = ["A recording is a row of numbers. Each dot is one sample of the wave.",
                 "This wave is two tones added together: a loud slow one and a quiet fast one.",
                 "The spectrum separates the sum: one bar per tone, drawn at its frequency."]
    items += [(caption(f, 580, i + 1, s), i, i + 1) for i, s in enumerate(sentences)]
    f.add(f.timeline(items, seconds, 3), f.pearls(960 - 30 - 36, 618 - 26, 3, seconds))
    return f


def leakage():
    f = Figure("math-leakage", 960, 712, "Without a window a tone between two bins leaks into every bin and hides "
               "a quiet tone; with a Hann window the leak falls away")
    seconds = 4.5
    f.add(f.text(40, 54, "A tone between two bins leaks", 26, weight=700))
    left, right = 80, 920

    # The idea, drawn with a buffer of 2.64 cycles so that the join can be seen.
    mid, scale, tile, cycles = 188, 40, (right - left) / 3, 2.64
    f.add(f.text(left, 96, "the idea: the transform treats the buffer as a loop", 16, "tx2"),
          plot_area(f, left - 20, 108, right - left + 40, 130),
          line(f, left, mid, right, mid, "tx3", 1.5))
    for t in (1, 2):
        f.add(line(f, left + t * tile, 114, left + t * tile, 232, "tx3", 1.5, True))
    f.add(f.text(left + tile / 2, 262, "the buffer", 16, "ink", weight=600, anchor="middle"),
          f.text(left + tile * 1.5, 262, "the same again", 16, "tx3", anchor="middle"),
          f.text(left + tile * 2.5, 262, "and again", 16, "tx3", anchor="middle"))

    def loop(window):
        pts = []
        for t in range(3):
            for k in range(141):
                u = k / 140
                pts.append((left + (t + u) * tile, mid - scale * window_at(window, u, 1) * math.sin(TAU * cycles * u)))
        return pts

    jump = mid - scale * math.sin(TAU * cycles) / 2
    rings = "".join(f'<circle cx="{n(left + t * tile)}" cy="{n(jump)}" r="22" {f._cls(fill=None, stroke="berry")} '
                    'stroke-width="2" stroke-dasharray="5 4"/>' for t in (1, 2))
    plain = path(f, loop("none"), "berry", 2.5) + rings + "".join(f.text(left + t * tile + 10, 134, "a jump", 16, "berry", weight=600) for t in (1, 2))
    envelope = [(left + k / 60 * tile, mid - scale * window_at("hann", k / 60, 1)) for k in range(61)]
    faded = (path(f, envelope, "honey", 2, dashed=True) + path(f, loop("hann"), "matcha", 2.5)
             + f.text(left + tile / 2, 134, "the window", 16, "honey", weight=600, anchor="middle"))

    # The program's signal: 0.8 at 505 Hz and 0.003 at 656.25 Hz, 1024 samples at 8000 a second.
    samples = [0.8 * math.sin(TAU * 505 * i / 8000) + 0.003 * math.sin(TAU * 656.25 * i / 8000) for i in range(1024)]
    first, last = 40, 110
    top, base, floor = 322, 582, -120.0
    f.add(f.text(left, 308, "the spectrum of the program's 1,024 samples, in decibels", 16, "tx2"),
          plot_area(f, left - 20, top - 4, right - left + 40, base - top + 16))

    def bin_x(k):
        return left + (right - left) * (k - first) / (last - first)

    def db_y(db):
        return top + 6 + (base - top - 6) * db / floor

    for db in (0, -40, -80, -120):
        f.add(line(f, left, db_y(db), right, db_y(db), "line", 1.5, db != -120),
              f.text(left - 30, db_y(db) + 6, str(db), 16, "tx3", "mono", anchor="end"))
    f.add(f.text(left - 30, db_y(-120) + 30, "dB", 16, "tx3", "mono", anchor="end"))
    for hz in (400, 500, 600, 700, 800):
        x = bin_x(hz / (8000 / 1024))
        f.add(line(f, x, base + 6, x, base + 12, "tx3", 1.5), f.text(x, base + 34, f"{hz} Hz", 16, "tx3", "mono", anchor="middle"))

    def trace(window):
        mags = spectrum(samples, window)
        return [(bin_x(k), db_y(decibels(mags[k], floor))) for k in range(first, last + 1)]

    quiet_x = bin_x(84)
    none = trace("none")
    hann = trace("hann")
    under = (path(f, none, "berry", 2.5)
             + f.note(quiet_x + 36, 340, 250, ["0.003 at 656 Hz is in here,", "below the loud tone's leak."], "berry",
                      title="The quiet tone", tail="left"))
    clear = (path(f, none, "berry", 2, opacity=0.4, dashed=True) + path(f, hann, "matcha", 2.5)
             + f.note(quiet_x + 36, 394, 250, ["Almost 40 dB clear of the", "leak around it."], "matcha",
                      title="The quiet tone", tail="left"))
    chips = [f.chip(0, 32, "Window::None", "berry"), f.chip(0, 32, "Window::Hann", "matcha")]
    chips = [f.group(c, transform=f"translate({n(920 - c.w)},0)") for c in chips]
    items = [(plain + under + chips[0], 0, 1), (faded + clear + chips[1], 1, 2)]
    sentences = ["No window: the loop does not close, and the loud tone's leak hides the quiet one.",
                 "A Hann window fades both ends to zero: the leak falls away steeply."]
    items += [(caption(f, 674, i + 1, s), i, i + 1) for i, s in enumerate(sentences)]
    f.add(f.timeline(items, seconds, 2), f.pearls(960 - 30 - 18, 712 - 26, 2, seconds))
    return f


def decibel_levels():
    f = Figure("math-decibels", 960, 440, "Four magnitudes, each a tenth of the one before: on a plain scale only "
               "two can be seen, as levels they are evenly spaced")
    f.add(f.text(40, 54, "Quiet values on a decibel scale", 26, weight=700))
    mags = [1.0, 0.1, 0.01, 0.001]
    labels = ["1", "0.1", "0.01", "0.001"]
    base, height = 350, 210

    def panel(x, title, values, tops):
        out = [f.text(x, 100, title, 16, "tx2"), plot_area(f, x, 112, 340, base - 112 + 46),
               line(f, x + 16, base, x + 324, base, "tx3", 1.5)]
        for i, v in enumerate(values):
            cx = x + 60 + i * 80
            out.append(bar(f, cx - 22, base - height * v, 44, height * v, "peach"))
            out.append(f.text(cx, base + 28, labels[i], 16, "ink", "mono", anchor="middle"))
            out.append(f.text(cx, base - height * v - 10, tops[i], 16, "tx2", "mono", anchor="middle"))
        return "".join(str(p) for p in out)

    f.add(panel(40, "magnitudes on a plain scale", mags, ["", "", "", ""]))
    levels = [to_level(m, -60) for m in mags]
    f.add(panel(580, "the same four as levels", levels, ["0 dB", "-20 dB", "-40 dB", "-60 dB"]))
    f.add(f.arrow(400, 230, 560, 230, "ink", flow=True),
          f.text(480, 212, "to_levels(m, -60)", 16, "ink", "mono", 600, "middle"),
          f.text(480, 262, "every tenth is one", 16, "tx2", anchor="middle"),
          f.text(480, 284, "equal step down", 16, "tx2", anchor="middle"))
    f.add(f.text(40, 420, "magnitude", 16, "tx3"), f.text(580, 420, "magnitude, with its decibels above the bar", 16, "tx3"))
    return f


# ----------------------------------------------------------------- chapter 2

def iq_circle():
    f = Figure("math-iq-circle", 960, 450, "An IQ sample is a point; a tone is the point going round a circle, and "
               "I and Q are its horizontal and vertical positions over time")
    seconds, steps = 6.0, 48
    f.add(f.text(40, 54, "A tone as a point on a circle", 26, weight=700))
    cx, cy, r = 210, 248, 112
    f.add(line(f, cx - 150, cy, cx + 150, cy, "tx3", 1.5), line(f, cx, cy - 150, cx, cy + 150, "tx3", 1.5),
          f.text(cx + 158, cy + 6, "I", 18, "peach", "mono", 700), f.text(cx - 5, cy - 158, "Q", 18, "sky", "mono", 700),
          f'<circle cx="{cx}" cy="{cy}" r="{r}" {f._cls(fill=None, stroke="ink")} stroke-width="2"/>')
    rest_angle = 50

    def turn(fn):
        frames = []
        for k in range(steps + 1):
            dx, dy = fn(TAU * k / steps)
            frames.append((100 * k / steps, f"transform:translate({n(dx)}px,{n(dy)}px)"))
        dx, dy = fn(math.radians(rest_angle))
        return frames, f"transform:translate({n(dx)}px,{n(dy)}px)"

    # The point, on an arm that turns anticlockwise. The unseen circle keeps the centre of the
    # group's box on the centre of the turn.
    arm = (f'<circle cx="{cx}" cy="{cy}" r="{r + 14}" fill="none" stroke="none"/>'
           + line(f, cx, cy, cx + r, cy, "ink", 2) + dot(f, cx + r, cy, 9, "ink", "bg", 2))
    f.add(f.animate(arm, [(0, "transform:rotate(0deg)"), (100, "transform:rotate(-360deg)")], seconds,
                    rest=f"transform:rotate(-{rest_angle}deg)", origin="center"))
    frames, rest = turn(lambda a: (r * math.cos(a), 0))
    f.add(f.animate(dot(f, cx, cy, 7, "peach", "bg", 2), frames, seconds, rest=rest))
    frames, rest = turn(lambda a: (0, -r * math.sin(a)))
    f.add(f.animate(dot(f, cx, cy, 7, "sky", "bg", 2), frames, seconds, rest=rest))
    f.add(f.text(cx, cy + 186, "anticlockwise: a positive frequency", 16, "tx2", anchor="middle"))

    # I and Q against time, one turn wide.
    left, right, mid, scale = 470, 910, 248, 100
    f.add(f.text(left, 100, "sample after sample", 16, "tx2"),
          plot_area(f, left - 20, 112, right - left + 40, 272), line(f, left, mid, right, mid, "tx3", 1.5))
    width = right - left
    cosine = [(left + width * k / 120, mid - scale * math.cos(TAU * k / 120)) for k in range(121)]
    sine = [(left + width * k / 120, mid - scale * math.sin(TAU * k / 120)) for k in range(121)]
    f.add(path(f, cosine, "peach", 3), path(f, sine, "sky", 3),
          f.text(right - 150, 100, "I: how far right", 16, "peach", weight=600, anchor="end"),
          f.text(right, 100, "Q: how far up", 16, "sky", weight=600, anchor="end"))
    cursor = line(f, left, 122, left, 374, "ink", 1.5, True)
    frames, rest = turn(lambda a: (width * a / TAU, 0))
    f.add(f.animate(cursor, frames[:1] + frames[-1:], seconds, rest=rest))
    frames, rest = turn(lambda a: (width * a / TAU, -scale * math.cos(a)))
    f.add(f.animate(dot(f, left, mid, 7, "peach", "bg", 2), frames, seconds, rest=rest))
    frames, rest = turn(lambda a: (width * a / TAU, -scale * math.sin(a)))
    f.add(f.animate(dot(f, left, mid, 7, "sky", "bg", 2), frames, seconds, rest=rest))
    f.add(f.text(left, 420, "one turn of the circle is one cycle of the tone", 16, "tx2"))
    return f


def iq_order():
    f = Figure("math-iq-order", 960, 470, "forward leaves bins in the transform's order: zero, the positive "
               "frequencies, then the negative ones; spectrum_iq swaps the halves so frequency rises left to right")
    f.add(f.text(40, 54, "Where each frequency ends up", 26, weight=700),
          f.text(920, 52, "frequencies in steps of rate / n, drawn for n = 8", 16, "tx2", anchor="end"))
    x, w = 80, 100
    minus = "\u2212"
    f.add(f.text(x, 104, "after " + f.tt("fft.forward(iq)") + ": the transform's own order", 16, "tx2", raw=True))
    a = f.cells(x, 140, ["0", "+1", "+2", "+3", minus + "4", minus + "3", minus + "2", minus + "1"], w=w,
                states=["honey"] * 4 + ["taro"] * 4, index=[f"bin {i}" for i in range(8)])
    b = f.cells(x, 300, [minus + "4", minus + "3", minus + "2", minus + "1", "0", "+1", "+2", "+3"], w=w,
                states=["taro"] * 4 + ["honey"] * 4, index=[f"out[{i}]" for i in range(8)], index_below=True)
    f.add(a, b)
    f.add(f.arrow(x + 2 * w, a.bottom + 12, x + 6 * w, b.top - 8, "honey", width=2.5),
          f.arrow(x + 6 * w, a.bottom + 12, x + 2 * w, b.top - 8, "taro", width=2.5))
    f.add(f.text(x, 252, "the two halves swap places", 16, "tx2"))
    f.add(line(f, b.cx(4), b.bottom + 30, b.cx(4), b.bottom + 44, "honey", 2),
          f.text(b.cx(4), b.bottom + 66, "0 Hz: where the radio is tuned", 16, "ink", weight=600, anchor="middle"))
    f.add(f.text(x, 448, "after " + f.tt("spectrum_iq(...)") + ": from the lowest frequency to the highest", 16,
                 "tx2", raw=True))
    return f


def simd_lanes():
    f = Figure("math-simd-lanes", 960, 440, "One instruction handles 1, 4, 8 or 16 numbers; a transform takes "
               "about a quarter, a fifth and a sixth of the plain C++ time")
    f.add(f.text(40, 54, "One instruction, several numbers", 26, weight=700))
    rows = [("plain C++", 0, 1, 11.3, "1", "tan"), ("SSE2, NEON", 4, 4, 3.2, "about 1/4", "sky"),
            ("AVX2", 8, 8, 2.5, "about 1/5", "honey"), ("AVX-512", 16, 16, 1.8, "about 1/6", "peach")]
    x, w, h, tx = 300, 27, 38, 764
    f.add(f.text(40, 104, "kernels", 16, "tx3"), f.text(168, 104, "simd_lanes()", 16, "tx3", "mono"),
          f.text(x, 104, "f32 handled by one instruction", 16, "tx3"), f.text(tx, 104, "time for a transform", 16, "tx3"))
    for i, (name, lanes, lit, micro, share, colour) in enumerate(rows):
        y = 124 + i * 66
        f.add(f.text(40, y + 25, name, 18, "ink", weight=600), f.chip(200, y + 4, str(lanes), colour))
        f.add(f.cells(x, y, [""] * 16, w=w, h=h, states=[colour] * lit + ["empty"] * (16 - lit), shadow=False))
        f.add(bar(f, tx, y + 9, 8 * micro, 20, colour, r=3),
              f.text(tx + 8 * micro + 10, y + 25, share, 16, "ink"))
    f.add(f.text(40, 396, "Relative times, rounded from docs/benchmarks.md.", 16, "tx2"),
          f.text(40, 420, "The widest set the processor has is chosen when the program runs.", 16, "tx2"))
    return f


# ----------------------------------------------------------------- chapter 3

def analyzer_frame(sample0, note):
    """One frame of the analyzer's sound at a fixed moment: its samples, bins, bands and levels."""
    rng = random.Random(7)
    siren = 4000 * 2 ** math.sin(sample0 / 48000 * 0.9)
    tones = ((0.5, 110), (0.4, note), (0.15, 2 * note), (0.1, siren))
    samples = [0.02 * (rng.random() - 0.5) + sum(a * math.sin(TAU * hz * (sample0 + i) / 48000) for a, hz in tones)
               for i in range(2048)]
    mags = spectrum(samples, "hann")
    bands = log_bands(mags, 48000, 55, 14080, 64)
    return samples, mags, bands, [to_level(b, -60) for b in bands]


def analyzer_pipeline():
    f = Figure("math-analyzer-pipeline", 960, 400, "The analyzer's pipeline: 2,048 samples become 1,024 bins, 64 "
               "bands, 64 levels and 64 peak marks, and then bars and a waterfall row")
    f.add(f.text(40, 54, "One tick of the analyzer", 26, weight=700),
          f.text(920, 52, "23 times a second", 16, "tx2", anchor="end"))
    samples, mags, bands, levels = analyzer_frame(0, 392.0)
    _, _, _, before = analyzer_frame(24000, 523.25)
    peaks = [max(a, b - 0.12) for a, b in zip(levels, before)]
    w, h, gap, top = 134, 206, 21.2, 96
    tw, th = 110, 72
    stages = [("synthesize", "2,048 samples", "tan"), ("spectrum", "1,024 bins", "peach"),
              ("log_bands", "64 bands", "peach"), ("to_levels", "64 levels", "peach"),
              ("peak_hold", "64 marks", "peach"), ("view", "bars, one row", "berry")]

    def thumb(i, x, y):
        base = y + th
        out = line(f, x, base, x + tw, base, "tx3", 1.5)
        if i == 0:
            pts = [(x + tw * k / 300, y + th / 2 - 30 * samples[k]) for k in range(0, 301, 2)]
            return path(f, pts, "ink", 1.5)
        if i == 1:  # every bin on an even scale of hertz: the tones are crowded into the left edge
            for k, m in enumerate(mags):
                if m > 0.02:
                    out += line(f, x + tw * k / 1024, base, x + tw * k / 1024, base - th * min(m * 2, 1), "peach", 1.5)
            return out
        values = bands if i == 2 else levels
        for b in range(64):
            v = min(values[b] * 2, 1) if i == 2 else values[b]
            if v > 0.01:
                out += bar(f, x + tw * b / 64, base - th * v, tw / 64 + 0.3, th * v, "peach" if i < 5 else "matcha", r=0,
                           opacity=0.45 if i == 4 else None)
        if i == 4:
            for b in range(64):
                if peaks[b] > 0.02:
                    out += line(f, x + tw * b / 64, base - th * peaks[b] - 2, x + tw * (b + 1) / 64, base - th * peaks[b] - 2,
                                "ink", 2)
        return out

    for i, (name, count, colour) in enumerate(stages):
        x = 26 + i * (w + gap)
        f.add(f.box(x, top, w, h, color=colour))
        if i == 5:  # the screen: the bars, and the waterfall under them
            f.add(f.rect(x + 12, top + 14, tw, th + 34, fill="term", stroke="ink", width=1.5, r=4))
            for b in range(0, 64, 2):
                v = max(levels[b], levels[b + 1])
                if v > 0.01:
                    f.add(bar(f, x + 15 + (tw - 6) * b / 64, top + 16 + (th - 16) * (1 - v), (tw - 6) / 32 + 0.3,
                              (th - 16) * v, "matcha", r=0))
                for row in range(3):
                    source = levels if row < 2 else before
                    v = max(source[b], source[b + 1])
                    if v > 0.05:
                        f.add(bar(f, x + 15 + (tw - 6) * b / 64, top + th + 6 + row * 12, (tw - 6) / 32 + 0.3, 11,
                                  "honey", r=0, opacity=round(0.25 + 0.75 * v, 2)))
        else:
            f.add(thumb(i, x + 12, top + 16))
        f.add(f.text(x + w / 2, top + 150, name, 16, "ink", "mono", 600, "middle"),
              f.text(x + w / 2, top + 178, count, 16, "tx2", anchor="middle"))
        if i:
            f.add(f.arrow(x - gap + 1, top + h / 2, x - 2, top + h / 2, "ink", flow=True))
    f.add(f.text(40, 352, "Every stage writes into an array the model already owns. After Fft::create, "
                 "no stage allocates.", 16, "tx2"),
          f.text(40, 376, "The thumbnails are this tick's real data: on an even scale of hertz (spectrum) the "
                 "tones crowd the left edge.", 16, "tx2"))
    return f


def log_band_map():
    f = Figure("math-log-bands", 960, 504, "Bins are equally wide in hertz and bands equally wide in octaves: low "
               "bands are thinner than a bin, high bands cover several, and on screen every band is one bar")
    f.add(f.text(40, 54, "From bins to bands", 26, weight=700),
          f.text(920, 52, "the first 960 Hz of 24,000", 16, "tx2", anchor="end"))
    left, right, bin_hz = 50, 910, 48000 / 2048
    span = 41 * bin_hz

    def hz_x(hz):
        return left + (right - left) * hz / span

    # Bins.
    y = 112
    f.add(f.text(left, y - 12, "bins from spectrum(): 23.4 Hz each", 16, "tx2"))
    for k in range(41):
        f.add(f.rect(hz_x(k * bin_hz), y, hz_x(bin_hz) - left, 34, fill="panel", stroke="tx3", width=1.5, r=2))
    for hz in (0, 200, 400, 600, 800):
        f.add(line(f, hz_x(hz), y + 34, hz_x(hz), y + 42, "tx3", 1.5),
              f.text(hz_x(hz), y + 62, f"{hz} Hz", 16, "tx3", "mono", anchor="start" if hz == 0 else "middle"))

    # Bands on the same scale of hertz, coloured by octave.
    y2 = 280
    f.add(f.text(left, 216, "bands from log_bands(): eight to each octave", 16, "tx2"))
    edges = [55 * 2 ** (b / 8) for b in range(34)]
    colours = ["sky", "honey", "peach", "taro", "matcha"]
    for b in range(33):
        f.add(f.rect(hz_x(edges[b]), y2, hz_x(edges[b + 1]) - hz_x(edges[b]), 34, fill="panel",
                     stroke=colours[b // 8], width=1.5, r=2, tint=(colours[b // 8], 0.3)))
    thin = hz_x(edges[18])
    f.add(f.brace(hz_x(edges[0]), thin, y2 - 6, below=False), f.brace(thin + 4, hz_x(edges[33]), y2 - 6, below=False),
          f.text(left, y2 - 32, "thinner than a bin: read between two bins", 16, "ink"),
          f.text((thin + hz_x(edges[33])) / 2, y2 - 32, "a bin or more: the largest bin is used", 16, "ink", anchor="middle"))

    # The same bands as bars of equal width.
    y3, bw = 384, (right - left) / 33
    for b in range(33):
        f.add(f.rect(left + b * bw, y3, bw, 34, fill="panel", stroke=colours[b // 8], width=1.5, r=2,
                     tint=(colours[b // 8], 0.3)))
    for octave, label in enumerate(("55", "110", "220", "440", "880 Hz")):
        x = left + octave * 8 * bw
        f.add(line(f, x, y3 + 34, x, y3 + 42, "tx3", 1.5),
              f.text(x, y3 + 62, label, 16, "tx3", "mono", anchor="start" if octave == 0 else "middle"))
        f.add(line(f, hz_x(edges[octave * 8]), y2 + 34, x, y3, colours[octave], 1.5, True, 0.9))
    f.add(f.text(left, y3 + 94, "on screen: one bar per band, so every octave is as wide as the next", 16, "tx2"))
    return f


def shot_analyzer(find_bin):
    frames = term.capture([find_bin("analyzer")], 84, 30, [(1.0, None), (0.6, None), (0.6, None), (0.6, None)],
                          quit_keys=b"q")
    return term.render(frames, "analyzer", seconds=1.4, name="math-shot-analyzer")


def shot_analyzer_leak(find_bin):
    frames = term.capture([find_bin("analyzer")], 84, 30, [(0.3, None), (2.6, b"w")], quit_keys=b"q")
    return term.render(frames[-1], "analyzer", name="math-shot-analyzer-leak")


FIGURES = {"math-wave-spectrum": wave_spectrum, "math-leakage": leakage, "math-decibels": decibel_levels,
           "math-iq-circle": iq_circle, "math-iq-order": iq_order, "math-simd-lanes": simd_lanes,
           "math-analyzer-pipeline": analyzer_pipeline, "math-log-bands": log_band_map}
SHOTS = {"math-shot-analyzer": shot_analyzer, "math-shot-analyzer-leak": shot_analyzer_leak}
