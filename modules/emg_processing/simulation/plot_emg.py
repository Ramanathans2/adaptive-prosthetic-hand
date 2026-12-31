"""
plot_emg.py - draw SVG plots from the CSV files written by emg_demo.exe.

This script ONLY visualises numbers produced by the real C pipeline
(emg_demo.c). It performs no signal processing of its own.
Pure standard library (no matplotlib needed).

Usage:  python plot_emg.py <csv_dir> <image_dir>
"""
import csv
import os
import sys

FS_HZ = 1000
FILTERS = "HP 20 Hz Q0.707 | notch 50 Hz Q10 | LP 350 Hz Q0.707 | window 100 samples"
LABEL = "SYNTHETIC DATA - arbitrary units (a.u.), not human EMG"


def load(path):
    cols = {"t": [], "raw": [], "filt": [], "rect": [], "mav": [], "rms": []}
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            cols["t"].append(float(row["t_s"]))
            for key, name in (("raw", "raw_au"), ("filt", "filtered_au"), ("rect", "rectified_au"),
                              ("mav", "mav_au"), ("rms", "rms_au")):
                v = row[name]
                cols[key].append(float(v) if v != "" else None)
    return cols


def nice_ticks(lo, hi, n=5):
    if hi <= lo:
        hi = lo + 1.0
    span = hi - lo
    raw_step = span / n
    mag = 10 ** len(str(int(raw_step))) / 10 if raw_step >= 1 else 1.0
    while mag > raw_step:
        mag /= 10
    for m in (1, 2, 5, 10):
        step = m * mag
        if span / step <= n:
            break
    start = (lo // step) * step
    ticks = []
    v = start
    while v <= hi + 1e-9:
        if v >= lo - 1e-9:
            ticks.append(round(v, 10))
        v += step
    return ticks


class Svg:
    def __init__(self, w, h):
        self.w, self.h, self.items = w, h, []

    def add(self, s):
        self.items.append(s)

    def text(self, x, y, s, size=12, anchor="start", color="#222", weight="normal"):
        s = s.replace("&", "&amp;").replace("<", "&lt;")
        self.add(f'<text x="{x:.1f}" y="{y:.1f}" font-size="{size}" text-anchor="{anchor}" '
                 f'fill="{color}" font-weight="{weight}">{s}</text>')

    def panel(self, x0, y0, w, h, t, series, ylabel, title):
        vals = [v for _, ys, _, _ in series for v in ys if v is not None]
        lo, hi = min(vals), max(vals)
        pad = 0.05 * (hi - lo if hi > lo else 1.0)
        lo, hi = lo - pad, hi + pad
        t0, t1 = t[0], t[-1]
        sx = lambda tv: x0 + (tv - t0) / (t1 - t0) * w
        sy = lambda v: y0 + h - (v - lo) / (hi - lo) * h
        self.add(f'<rect x="{x0}" y="{y0}" width="{w}" height="{h}" fill="#fff" stroke="#999"/>')
        for tick in nice_ticks(lo, hi):
            yy = sy(tick)
            self.add(f'<line x1="{x0}" y1="{yy:.1f}" x2="{x0 + w}" y2="{yy:.1f}" stroke="#eee"/>')
            self.text(x0 - 6, yy + 4, f"{tick:g}", 10, "end", "#555")
        for tick in nice_ticks(t0, t1, 6):
            xx = sx(tick)
            self.add(f'<line x1="{xx:.1f}" y1="{y0 + h}" x2="{xx:.1f}" y2="{y0 + h + 4}" stroke="#555"/>')
            self.text(xx, y0 + h + 16, f"{tick:g}", 10, "middle", "#555")
        self.text(x0 + w / 2, y0 + h + 30, "time [s]", 11, "middle")
        self.add(f'<text x="{x0 - 42}" y="{y0 + h / 2}" font-size="11" fill="#222" text-anchor="middle" '
                 f'transform="rotate(-90 {x0 - 42} {y0 + h / 2})">{ylabel}</text>')
        self.text(x0, y0 - 6, title, 12, "start", "#111", "bold")
        lx = x0 + w - 4
        for i, (label, ys, color, width) in enumerate(series):
            segs, cur = [], []
            for tv, v in zip(t, ys):
                if v is None:
                    if len(cur) > 1:
                        segs.append(cur)
                    cur = []
                else:
                    cur.append(f"{sx(tv):.1f},{sy(v):.1f}")
            if len(cur) > 1:
                segs.append(cur)
            for seg in segs:
                self.add(f'<polyline fill="none" stroke="{color}" stroke-width="{width}" points="{" ".join(seg)}"/>')
            self.text(lx, y0 + 14 + 14 * i, label, 11, "end", color, "bold")

    def save(self, path, title):
        head = (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {self.w} {self.h}" width="{self.w}" '
                f'height="{self.h}" font-family="Segoe UI, Arial, sans-serif"><title>{title}</title>'
                f'<rect width="{self.w}" height="{self.h}" fill="#ffffff"/>')
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(head + "\n" + "\n".join(self.items) + "\n</svg>\n")


def header(svg, title):
    svg.text(20, 22, title, 15, "start", "#111", "bold")
    svg.text(20, 40, f"{LABEL} | fs = {FS_HZ} Hz | {FILTERS}", 11, "start", "#b00")


def main():
    csv_dir, img_dir = sys.argv[1], sys.argv[2]
    rest = load(os.path.join(csv_dir, "emg_demo_rest.csv"))
    act = load(os.path.join(csv_dir, "emg_demo_activity.csv"))
    os.makedirs(img_dir, exist_ok=True)

    s = Svg(900, 520)
    header(s, "EMG demo 1: resting signal - raw vs filtered")
    s.panel(80, 70, 790, 160, rest["t"], [("raw (DC 500 + noise)", rest["raw"], "#1f5fbf", 1)], "raw [a.u.]", "Original")
    s.panel(80, 310, 790, 160, rest["t"], [("filtered (HP+notch+LP)", rest["filt"], "#d9480f", 1)], "filtered [a.u.]",
            "Processed: DC offset removed")
    s.save(os.path.join(img_dir, "emg_demo_resting.svg"), "EMG resting signal (synthetic)")

    s = Svg(900, 520)
    header(s, "EMG demo 2+3: activation bursts with 50 Hz, motion and HF noise - before / after filtering")
    s.panel(80, 70, 790, 160, act["t"], [("raw", act["raw"], "#1f5fbf", 0.6)], "raw [a.u.]",
            "Original: DC 500, 50 Hz (30), 1 Hz motion (20), bursts sd 40 and 80")
    s.panel(80, 310, 790, 160, act["t"], [("filtered", act["filt"], "#d9480f", 0.6)], "filtered [a.u.]",
            "Processed: high-pass, 50 Hz notch, low-pass")
    s.save(os.path.join(img_dir, "emg_demo_filtering.svg"), "EMG filtering (synthetic)")

    s = Svg(900, 520)
    header(s, "EMG demo 4+5: rectified signal and smoothed RMS envelope")
    s.panel(80, 70, 790, 160, act["t"], [("filtered", act["filt"], "#888", 0.6)], "filtered [a.u.]", "Input to rectifier")
    s.panel(80, 310, 790, 160, act["t"], [("|filtered| (rectified)", act["rect"], "#9ab", 0.6),
                                          ("RMS envelope (100 ms)", act["rms"], "#d9480f", 1.8)],
            "[a.u.]", "Processed: full-wave rectification and envelope")
    s.save(os.path.join(img_dir, "emg_demo_envelope.svg"), "EMG rectification and envelope (synthetic)")

    s = Svg(900, 300)
    header(s, "EMG demo 6: MAV vs RMS envelope (same 100-sample window)")
    s.panel(80, 70, 790, 170, act["t"], [("RMS", act["rms"], "#d9480f", 1.5), ("MAV", act["mav"], "#1f5fbf", 1.5)],
            "[a.u.]", "MAV/RMS ~ 0.80 for Gaussian-like bursts")
    s.save(os.path.join(img_dir, "emg_demo_mav_vs_rms.svg"), "EMG MAV vs RMS (synthetic)")
    print("plots written:", ", ".join(sorted(f for f in os.listdir(img_dir) if f.startswith("emg_demo_"))))


if __name__ == "__main__":
    main()
