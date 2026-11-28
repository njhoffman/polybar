#!/usr/bin/env python3
"""Compare two revisions' benchmark results on one host.

  bench/compare.py [--host HOST] [BASE [HEAD]]

BASE and HEAD are revision labels (`rev`, as git describe printed them) or
commit prefixes; the newest record of each is used. Without them: the two newest
distinct revisions in the host's file. Every metric is lower-is-better except
ipc_msgs. Changes within --threshold percent are noise and shown as "~";
--fail-on-regression exits 1 when any metric got worse by more than that.
"""

import argparse
import json
import os
import socket
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HIGHER_IS_BETTER = {"ipc_msgs"}


def load_records(path):
    records = []
    with open(path) as f:
        for n, line in enumerate(f, 1):
            line = line.strip()
            if not line:
                continue
            try:
                records.append(json.loads(line))
            except json.JSONDecodeError as e:
                raise SystemExit(f"compare: {path}:{n}: {e}")
    return records


def find(records, ref):
    """Newest record whose rev equals ref or whose commit starts with it."""
    for r in reversed(records):
        if r.get("rev") == ref or (len(ref) >= 7 and r.get("commit", "").startswith(ref)):
            return r
    raise SystemExit(f"compare: no record for {ref}")


def newest_two(records):
    seen, picked = set(), []
    for r in reversed(records):
        key = r.get("commit") or r.get("rev")
        if key not in seen:
            seen.add(key)
            picked.append(r)
        if len(picked) == 2:
            return picked[1], picked[0]
    raise SystemExit("compare: need results for two revisions")


def flatten(record):
    """{"micro/<bench>": v, "e2e/<config>/<metric>": v}"""
    out = {}
    for name, v in record.get("micro", {}).items():
        out[f"micro/{name}"] = v
    for cfg, metrics in record.get("e2e", {}).items():
        for metric, v in metrics.items():
            out[f"e2e/{cfg}/{metric}"] = v
    return out


def compare(base, head, threshold):
    """Rows of (metric, base, head, percent change or None, verdict)."""
    b, h = flatten(base), flatten(head)
    rows = []
    for metric in sorted(set(b) | set(h)):
        bv, hv = b.get(metric), h.get(metric)
        if bv is None or hv is None:
            rows.append((metric, bv, hv, None, "new" if bv is None else "gone"))
            continue
        pct = (hv - bv) / bv * 100 if bv else 0.0
        better = -pct if metric.rsplit("/", 1)[-1] not in HIGHER_IS_BETTER else pct
        if abs(pct) <= threshold:
            verdict = "~"
        elif better > 0:
            verdict = "better"
        else:
            verdict = "WORSE"
        rows.append((metric, bv, hv, pct, verdict))
    return rows


def fmt(v):
    if v is None:
        return "-"
    return f"{v:,.2f}" if isinstance(v, float) else f"{v:,}"


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("base", nargs="?")
    ap.add_argument("head", nargs="?")
    ap.add_argument("--host", default=socket.gethostname().split(".")[0])
    ap.add_argument("--results", help="results file (default bench/results/<host>.jsonl)")
    ap.add_argument("--threshold", type=float, default=5.0, help="percent treated as noise")
    ap.add_argument("--fail-on-regression", action="store_true")
    args = ap.parse_args(argv)

    path = args.results or os.path.join(ROOT, "bench", "results", f"{args.host}.jsonl")
    if not os.path.exists(path):
        raise SystemExit(f"compare: no results for {args.host} ({os.path.relpath(path, ROOT)})")
    records = load_records(path)
    if args.base:
        base = find(records, args.base)
        head = find(records, args.head) if args.head else records[-1]
    else:
        base, head = newest_two(records)

    print(f"{args.host}: {base['rev']} ({base['date']}) -> {head['rev']} ({head['date']})")
    for r in (base, head):
        if r.get("loaded"):
            print(f"warning: {r['rev']} was measured on a loaded machine "
                  f"({r.get('load_before')}/core); treat it with suspicion")
        if r.get("build_type") != "Release":
            print(f"warning: {r['rev']} is a {r.get('build_type') or 'unknown'} build, not Release")
    rows = compare(base, head, args.threshold)
    width = max(len(r[0]) for r in rows) if rows else 10
    print(f"{'metric':<{width}}  {'base':>14}  {'head':>14}  {'change':>8}")
    worse = 0
    for metric, bv, hv, pct, verdict in rows:
        change = "" if pct is None else f"{pct:+.1f}%"
        print(f"{metric:<{width}}  {fmt(bv):>14}  {fmt(hv):>14}  {change:>8}  {verdict}")
        worse += verdict == "WORSE"
    print(f"{worse} metric(s) worse by more than {args.threshold:g}%")
    return 1 if worse and args.fail_on_regression else 0


if __name__ == "__main__":
    sys.exit(main())
