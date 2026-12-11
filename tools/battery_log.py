#!/usr/bin/env python3
"""Reads the output of the BATLOG serial command and prints a plain summary.

    python tools/battery_log.py batlog.txt

Per row (one a minute): the raw voltage, the slow voltage, the state, the percentage shown and the
PMU's own gauge (which is logged only to compare, never shown). The summary lists the biggest
one-minute steps of the shown value and of the PMU gauge: a steady reading has steps of 0 or 1.
"""
import sys

STATES = {0: "battery", 1: "charging", 2: "done", 3: "usb idle"}

def main(path):
    rows = []
    for line in open(path, encoding="utf-8", errors="ignore"):
        if not line.startswith("BATLOG ") or line.startswith("BATLOG min_ago"):
            continue
        try:
            a, mv, slow, st, usb, gauge, shown = [int(x) for x in line[7:].strip().split(",")]
        except ValueError:
            continue
        rows.append((a, mv, slow, st, usb, gauge, shown))
    if not rows:
        print("no BATLOG rows found")
        return 1
    print("min_ago   mV  slow  state     shown  pmu_gauge")
    for a, mv, slow, st, usb, gauge, shown in rows:
        print(f"{a:7d} {mv:5d} {slow:5d}  {STATES.get(st, st):9s} {shown:5d} {gauge:9d}")
    def worst(i):
        d = [(abs(rows[k][i] - rows[k - 1][i]), rows[k][0]) for k in range(1, len(rows)) if rows[k][i] >= 0 and rows[k - 1][i] >= 0]
        return max(d) if d else (0, 0)
    ws, wg = worst(6), worst(5)
    print(f"\nrows: {len(rows)}; biggest one-minute step: shown {ws[0]} (at {ws[1]} min ago), PMU gauge {wg[0]} (at {wg[1]} min ago)")
    return 0

if __name__ == "__main__":
    sys.exit(main(sys.argv[1]) if len(sys.argv) > 1 else print(__doc__) or 1)
