#!/usr/bin/env python3
"""Turns the output of the POWERLOG serial command into a plain table of battery use.

Usage:
    python tools/battery_report.py log.txt [--mah 400]

log.txt is whatever the serial console printed for POWERLOG: lines "PLOG <seconds> <mV> <percent> <state>"
(state 0 awake, 1 dim, 2 screen off, 3 standby clock) and, in newer firmware, three more numbers: light-sleep
wake-ups since boot, chip speed in MHz, and the PWRX experiment bits. Everything else is ignored. The firmware only logs
while on battery, a sample every two minutes. A pair of samples counts when both are in the same state,
the gap is at most three sample intervals and the charge did not rise (a charger or a bump).

With --mah the percent an hour is also shown as milliamps: percent_per_hour * capacity / 100. That is only as
good as the 1 % steps of the gauge, so short runs give coarse numbers; the voltage column shows the trend.
"""
import argparse
import sys

STATES = ["awake", "dim", "screen off", "standby clock"]
EVERY_S = 120


def parse(lines):
    out = []
    for ln in lines:
        p = ln.split()
        if len(p) in (5, 8) and p[0] == "PLOG":
            try:
                v = tuple(int(x) for x in p[1:])
                out.append(v + (0, 0, 0) if len(v) == 4 else v)   # older logs: no wakes / cpu / experiment columns
            except ValueError:
                pass
    return out


def report(samples, mah=None):
    """Returns (rows, total_minutes); a row is (state name, minutes, percent lost, percent/h, mV change, mA)."""
    acc = {s: [0, 0, 0] for s in range(len(STATES))}   # seconds, percent lost, mV lost
    for (t0, mv0, pc0, st0, *_), (t1, mv1, pc1, st1, *_) in zip(samples, samples[1:]):
        if t1 <= t0 or t1 - t0 > 3 * EVERY_S or st0 != st1 or st0 >= len(STATES) or pc1 > pc0:
            continue
        a = acc[st0]
        a[0] += t1 - t0
        a[1] += pc0 - pc1
        a[2] += mv0 - mv1
    rows = []
    for s, (sec, drop, dmv) in acc.items():
        if sec == 0:
            continue
        hours = sec / 3600.0
        rate = drop / hours
        rows.append((STATES[s], sec / 60.0, drop, rate, dmv, rate * mah / 100.0 if mah else None))
    return rows, sum(a[0] for a in acc.values()) / 60.0


def wake_rate(samples):
    """Light-sleep wake-ups per second between the first and last sample of one boot (0 if not logged)."""
    best = 0.0
    for a, b in zip(samples, samples[1:]):
        if b[0] > a[0] and b[5] and b[4] >= a[4]:
            best = max(best, (b[4] - a[4]) / float(b[0] - a[0]))
    return best


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("log")
    ap.add_argument("--mah", type=float, default=None, help="battery capacity in mAh")
    args = ap.parse_args(argv)
    with open(args.log, encoding="utf-8", errors="replace") as f:
        samples = parse(f)
    if len(samples) < 2:
        print("not enough PLOG samples in", args.log)
        return 1
    rows, mins = report(samples, args.mah)
    print("%d samples, %.0f minutes usable, charge %d %% -> %d %%, %d mV -> %d mV" % (
        len(samples), mins, samples[0][2], samples[-1][2], samples[0][1], samples[-1][1]))
    if not rows:
        print("no usable pairs (all gaps too long, state changes, or the charge rose)")
        return 1
    if samples[-1][5]:
        print("last sample: chip %d MHz, %d light-sleep wake-ups since boot, experiments %d; fastest wake rate %.1f per second" % (
            samples[-1][5], samples[-1][4], samples[-1][6], wake_rate(samples)))
    head = "%-14s %8s %8s %10s %8s" % ("state", "minutes", "lost %", "% / hour", "mV lost")
    if args.mah:
        head += " %8s" % "mA"
    print(head)
    for name, m, drop, rate, dmv, ma in rows:
        line = "%-14s %8.0f %8d %10.2f %8d" % (name, m, drop, rate, dmv)
        if ma is not None:
            line += " %8.1f" % ma
        if m < 30:
            line += "   (under 30 min: rough)"
        print(line)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
