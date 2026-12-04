#!/usr/bin/env python3
"""Measure what each module of a real bar costs, one module at a time.

  bench/modules.py [--bars top bottom] [--duration 60] [--only m1 m2]

For every module in the bars' modules-left/center/right (read from the user's
config with `polybar --dump`, so ${env:...} lists resolve), a bar holding that
module alone runs on its own Xvfb (with an i3 on it unless --wm none, for the
i3 and xwindow modules), from a wrapper config that includes the real one and
inherits the real bar. After --warmup seconds it measures for --duration:

  own       CPU time of the polybar process, all threads (schedstat, ns)
  children  CPU time of the processes it starts: scripts, exec, tail jobs
            (reaped ones through its cutime/cstime, live ones through their
            schedstat; see children_cpu())
  wakeups   context switches of polybar's threads per second
  spawned   processes started below polybar (sampled every 0.25 s, so very
            short-lived ones can be missed)
  rss       peak RSS of polybar alone

A bar with nothing but an empty custom/text module is measured first; `net` is
a module's total (own + children) minus that bar's. The environment is the one
of a running bar (--env-pid, default the first polybar of this user), so the
modules see the variables launch.sh sets and the session's D-Bus and sound
server.

The record (one per run, every bar) is appended to
bench/results/<host>-modules.jsonl; the table printed at the end compares each
module with the newest earlier record of the same host (--no-compare to skip).
It waits for a quiet machine like run.py (--max-load, --wait, --force).
"""

import argparse
import datetime
import glob
import json
import os
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import run  # noqa: E402

ROOT = run.ROOT


def log(msg):
    print(f"modules: {msg}", file=sys.stderr, flush=True)


# --- processes --------------------------------------------------------------


def read_stat(pid, proc="/proc"):
    """(ppid, cutime + cstime in seconds) from /proc/PID/stat."""
    with open(f"{proc}/{pid}/stat") as f:
        fields = f.read().rsplit(")", 1)[1].split()
    ticks = os.sysconf("SC_CLK_TCK")
    return int(fields[1]), (int(fields[13]) + int(fields[14])) / ticks


def descendants(pid, proc="/proc"):
    """Every process below pid."""
    children = {}
    for d in glob.glob(f"{proc}/[0-9]*"):
        try:
            child = int(os.path.basename(d))
            ppid, _ = read_stat(child, proc)
        except (OSError, ValueError, IndexError):
            continue
        children.setdefault(ppid, []).append(child)
    out, todo = [], [pid]
    while todo:
        for c in children.get(todo.pop(), []):
            out.append(c)
            todo.append(c)
    return out


def snapshot(pid, proc="/proc"):
    """What children_cpu() needs at one moment: pid's reaped-children time and
    each live descendant's own CPU time."""
    _, reaped = read_stat(pid, proc)
    live = {}
    for d in descendants(pid, proc):
        try:
            live[d] = run.proc_cpu_seconds(d, proc)
        except OSError:
            pass  # it exited
    return {"reaped": reaped, "live": live}


def children_cpu(before, after):
    """CPU seconds the processes below a bar used between two snapshots.

    Reaped children reach the bar's cutime/cstime with their whole lifetime
    (grandchildren too, through the shell that reaped them), so: the growth of
    that, plus the growth of every descendant still alive at the end (all of it
    for one started in between), minus the time a process alive at the start
    and reaped since had already used then (counted again in the reaped sum)."""
    total = after["reaped"] - before["reaped"]
    for pid, cpu in after["live"].items():
        total += cpu - before["live"].get(pid, 0.0)
    for pid, cpu in before["live"].items():
        if pid not in after["live"]:
            total -= cpu
    return max(total, 0.0)


def context_switches(pid, proc="/proc"):
    total = 0
    for status in glob.glob(f"{proc}/{pid}/task/*/status"):
        try:
            with open(status) as f:
                for line in f:
                    if line.startswith(("voluntary_ctxt_switches", "nonvoluntary_ctxt_switches")):
                        total += int(line.split()[1])
        except (OSError, ValueError):
            pass
    return total


def session_env(pid):
    """The environment of a running bar (launch.sh's variables, D-Bus, ...)."""
    with open(f"/proc/{pid}/environ", "rb") as f:
        pairs = [p.split(b"=", 1) for p in f.read().split(b"\0") if b"=" in p]
    return {k.decode(errors="replace"): v.decode(errors="replace") for k, v in pairs}


def running_bar():
    out = subprocess.run(["pgrep", "-u", str(os.getuid()), "-x", "polybar"], capture_output=True, text=True, check=False).stdout
    pids = out.split()
    return int(pids[0]) if pids else None


# --- configs ----------------------------------------------------------------


def wrapper_config(config, bar, modules):
    """A config that includes the real one and adds bar/bench-module: the real
    bar with only `modules` on its left."""
    return (f"include-file = {os.path.abspath(config)}\n\n"
            f"[bar/bench-module]\ninherit = bar/{bar}\n"
            f"modules-left = {' '.join(modules)}\nmodules-center =\nmodules-right =\n")


def empty_module_config(config, bar):
    return wrapper_config(config, bar, ["bench-empty"]) + "\n[module/bench-empty]\ntype = custom/text\nformat = \" \"\n"


def bar_modules(polybar, config, bar, env):
    """The bar's modules, left to right, as polybar resolves them."""
    names = []
    for key in ("modules-left", "modules-center", "modules-right"):
        out = subprocess.run([polybar, "-c", config, f"--dump={key}", bar], env=env, capture_output=True, check=False,
                             text=True)
        if out.returncode != 0:
            raise SystemExit(f"modules: cannot read {key} of bar/{bar}: {out.stderr.strip()}")
        names += out.stdout.split()
    return names


def module_disabled(logtext):
    for line in logtext.splitlines():
        if "Disabling module" in line:
            return line.split("reason:", 1)[-1].strip(" )") if "reason:" in line else line.strip()
    return None


# --- measuring --------------------------------------------------------------


class Display:
    """Xvfb plus (wm="i3") an i3 managing it."""

    def __init__(self, wm):
        self.x = run.Xvfb()
        self.env = {"DISPLAY": f":{self.x.num}"}
        self.wm = None
        self.dir = tempfile.mkdtemp(prefix="polybar-modules-")
        if wm == "i3":
            if not shutil.which("i3"):
                raise SystemExit("modules: i3 not found (--wm none to run without it)")
            cfg = os.path.join(self.dir, "i3.cfg")
            with open(cfg, "w") as f:
                f.write(f"font pango:monospace 8\nipc-socket {self.dir}/i3.sock\n")
            self.wm = subprocess.Popen(["i3", "-c", cfg], env=dict(os.environ, **self.env),
                                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            self.env["I3SOCK"] = f"{self.dir}/i3.sock"
            time.sleep(1)

    def stop(self):
        if self.wm and self.wm.poll() is None:
            self.wm.terminate()
            self.wm.wait(timeout=10)
        self.x.stop()
        shutil.rmtree(self.dir, ignore_errors=True)


def measure(polybar, config_text, env, wm, duration, warmup):
    disp = Display(wm)
    cfg = os.path.join(disp.dir, "bench.ini")
    with open(cfg, "w") as f:
        f.write(config_text)
    bar_env = dict(env, MONITOR="screen", **disp.env)
    bar_env.pop("WAYLAND_DISPLAY", None)
    logpath = os.path.join(disp.dir, "bar.log")
    logfile = open(logpath, "w")
    bar = subprocess.Popen([polybar, "-l", "warning", "-c", cfg, "bench-module"], env=bar_env,
                           stdout=logfile, stderr=subprocess.STDOUT, start_new_session=True)
    try:
        time.sleep(warmup)
        if bar.poll() is not None:
            with open(logpath) as f:
                text = f.read()
            return {"status": "exited", "reason": (module_disabled(text) or text.strip().splitlines()[-1:] or [""])[0]}
        own0, snap0, sw0, t0 = run.proc_cpu_seconds(bar.pid), snapshot(bar.pid), context_switches(bar.pid), \
            time.monotonic()
        seen = set(snap0["live"])
        spawned = 0
        end = t0 + duration
        while time.monotonic() < end:
            time.sleep(0.25)
            for d in descendants(bar.pid):
                if d not in seen:
                    seen.add(d)
                    spawned += 1
        own1, snap1, sw1, t1 = run.proc_cpu_seconds(bar.pid), snapshot(bar.pid), context_switches(bar.pid), \
            time.monotonic()
        secs = t1 - t0
        own = (own1 - own0) * 1000 / secs
        children = children_cpu(snap0, snap1) * 1000 / secs
        with open(logpath) as f:
            text = f.read()
        result = {
            "own_ms_per_s": round(own, 4),
            "children_ms_per_s": round(children, 4),
            "total_ms_per_s": round(own + children, 4),
            "wakeups_per_s": round((sw1 - sw0) / secs, 2),
            "spawned_per_min": round(spawned * 60 / secs, 1),
            "peak_rss_kb": run.proc_peak_rss_kb(bar.pid),
            "status": "ok",
        }
        reason = module_disabled(text)
        if reason:
            result.update(status="disabled", reason=reason)
        return result
    finally:
        if bar.poll() is None:
            os.killpg(bar.pid, signal.SIGTERM)
            try:
                bar.wait(timeout=10)
            except subprocess.TimeoutExpired:
                os.killpg(bar.pid, signal.SIGKILL)
        logfile.close()
        disp.stop()


# --- report -----------------------------------------------------------------


def previous_record(path, before_date):
    """The newest record in path older than before_date, or None."""
    best = None
    try:
        with open(path) as f:
            for line in f:
                line = line.strip()
                if not line:
                    continue
                rec = json.loads(line)
                if rec.get("date", "") < before_date and (best is None or rec["date"] > best["date"]):
                    best = rec
    except (OSError, ValueError):
        return None
    return best


def table(record, previous=None):
    """Rows sorted by total cost, with the change from previous where known."""
    lines = []
    for bar, data in record["bars"].items():
        base = data["baseline"]
        lines.append(f"bar/{bar}: an empty bar costs {base.get('total_ms_per_s', 0):.3f} ms/s, "
                     f"{base.get('wakeups_per_s', 0):.2f} wakeups/s")
        lines.append(f"  {'module':<26}{'total':>9}{'net':>9}{'own':>9}{'child':>9}{'wake/s':>8}{'spawn/min':>10}"
                     f"{'vs prev':>10}")
        prev = (previous or {}).get("bars", {}).get(bar, {}).get("modules", {})
        rows = sorted(data["modules"].items(), key=lambda kv: -kv[1].get("total_ms_per_s", -1))
        for name, m in rows:
            if m.get("status") not in ("ok", None):
                lines.append(f"  {name:<26}{m['status']}: {m.get('reason', '')}")
                continue
            delta = ""
            p = prev.get(name, {})
            if p.get("total_ms_per_s"):
                delta = f"{(m['total_ms_per_s'] - p['total_ms_per_s']) * 100 / p['total_ms_per_s']:+.0f}%"
            lines.append(f"  {name:<26}{m['total_ms_per_s']:>9.3f}{m['net_ms_per_s']:>9.3f}{m['own_ms_per_s']:>9.3f}"
                         f"{m['children_ms_per_s']:>9.3f}{m['wakeups_per_s']:>8.2f}{m['spawned_per_min']:>10.1f}"
                         f"{delta:>10}")
    lines.append("ms/s: milliseconds of CPU per second (1000 = one core); net: total minus the empty bar's")
    return "\n".join(lines)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--polybar", default=os.path.expanduser("~/.local/bin/polybar"))
    ap.add_argument("--config", default=os.path.expanduser("~/.config/polybar/config.ini"))
    ap.add_argument("--bars", nargs="+", default=["top-powerline", "bottom-powerline"])
    ap.add_argument("--only", nargs="*", help="measure only these modules")
    ap.add_argument("--skip-prefix", default="spacer-", help="modules to leave out (static separators)")
    ap.add_argument("--duration", type=float, default=60)
    ap.add_argument("--warmup", type=float, default=5)
    ap.add_argument("--wm", choices=["i3", "none"], default="i3")
    ap.add_argument("--env-pid", type=int, help="take the environment of this process (default: a running bar)")
    ap.add_argument("--max-load", type=float, default=0.25)
    ap.add_argument("--wait", type=float, default=300)
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--host", default=socket.gethostname().split(".")[0])
    ap.add_argument("--out", help="results file (default bench/results/<host>-modules.jsonl)")
    ap.add_argument("--no-compare", action="store_true")
    args = ap.parse_args(argv)

    pid = args.env_pid or running_bar()
    env = session_env(pid) if pid else dict(os.environ)
    if not pid:
        log("no running bar: using this shell's environment")

    load_before = run.load_per_core()
    if not run.wait_for_quiet(args.max_load, args.wait) and not args.force:
        raise SystemExit(f"modules: load stayed above {args.max_load}/core; --force to measure anyway")

    version = subprocess.run([args.polybar, "--version"], capture_output=True, text=True).stdout.split("\n")[0]
    record = {"date": datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds"),
              "host": args.host, "polybar": version, "duration": args.duration, "wm": args.wm,
              "load_before": round(load_before, 2), "loaded": run.load_per_core() > args.max_load, "bars": {}}
    for bar in args.bars:
        names = [m for m in bar_modules(args.polybar, args.config, bar, env)
                 if not m.startswith(args.skip_prefix) and (not args.only or m in args.only)]
        log(f"bar/{bar}: empty bar, then {len(names)} modules, {args.duration:g}s each")
        base = measure(args.polybar, empty_module_config(args.config, bar), env, args.wm, args.duration, args.warmup)
        mods = {}
        for i, name in enumerate(dict.fromkeys(names), 1):
            log(f"bar/{bar} [{i}/{len(names)}] {name}")
            m = measure(args.polybar, wrapper_config(args.config, bar, [name]), env, args.wm, args.duration,
                        args.warmup)
            if m.get("status") in ("ok", "disabled"):
                m["net_ms_per_s"] = round(m["total_ms_per_s"] - base.get("total_ms_per_s", 0), 4)
            mods[name] = m
        record["bars"][bar] = {"baseline": base, "modules": mods}
    record["load_after"] = round(run.load_per_core(), 2)

    out = args.out or os.path.join(ROOT, "bench", "results", f"{args.host}-modules.jsonl")
    previous = None if args.no_compare else previous_record(out, record["date"])
    run.write_record(out, record)
    print(table(record, previous))
    log(f"recorded in {out}")


if __name__ == "__main__":
    main()
