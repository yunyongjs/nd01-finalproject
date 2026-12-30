"""Replay the game's shake rule (firmware/main/gesture.c) over the IMU dataset.

Usage: python3 replay_shake_rule.py [path/to/nd01-mini-project-2/data/imu_dataset]
Writes results.csv (one row per recording) next to this script.

The rule: mean absolute deviation (MAD) of ax over the last SHAKE_SPAN samples,
"shake" when it is above SHAKE_MAD_MPS2. Both constants are read from gesture.c.
Every 0.5 s window of each 2 s take is checked, so a take counts as detected
if the rule would trigger at any moment in it.
"""
import csv
import re
import statistics as st
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[2]
DATA = Path(sys.argv[1]) if len(sys.argv) > 1 else REPO.parent / "nd01-mini-project-2/data/imu_dataset"
SRC = (REPO / "firmware/main/gesture.c").read_text()


def const(name):
    return float(re.search(rf"#define\s+{name}\s+([\d.]+)", SRC).group(1))


SPAN, LIMIT = int(const("SHAKE_SPAN")), const("SHAKE_MAD_MPS2")


def peak_mad(path):
    with open(path, newline="") as fh:
        ax = [float(r["ax"]) for r in csv.DictReader(fh)]
    out = []
    for i in range(len(ax) - SPAN + 1):
        w = ax[i:i + SPAN]
        m = sum(w) / SPAN
        out.append(sum(abs(v - m) for v in w) / SPAN)
    return max(out)


peaks = {}
rows = []
for g in ("shake", "run", "lift", "walk", "idle"):
    files = sorted((DATA / g).glob("*.csv"))
    if not files:
        sys.exit(f"no recordings in {DATA / g}")
    peaks[g] = [peak_mad(f) for f in files]
    rows += [(g, f.name, f"{p:.3f}", int(p > LIMIT)) for f, p in zip(files, peaks[g])]

with open(HERE / "results.csv", "w", newline="") as fh:
    csv.writer(fh).writerows([("gesture", "file", "peak_mad_ax_mps2", "detected_as_shake"), *rows])

low = min(peaks["shake"])  # the highest limit that still catches every shake (using >=)
print(f"rule: {SPAN} samples, limit {LIMIT} m/s^2; limit that catches every shake: {low:.3f}")
print("gesture  n  detected  at_low_limit  median    min    max")
for g, p in peaks.items():
    print(f"{g:7} {len(p):2}  {sum(v > LIMIT for v in p):8}  {sum(v >= low for v in p):12}  {st.median(p):6.2f} {min(p):6.2f} {max(p):6.2f}")
