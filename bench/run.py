#!/usr/bin/env python3
"""Run polybar's benchmarks and append one result record to bench/results/<host>.jsonl.

Two layers:
  micro  every bench.* binary in BUILD/benchmarks (Google Benchmark), median of
         --repetitions runs, in nanoseconds per iteration
  e2e    BUILD/bin/polybar on each bench/configs/*.ini under its own Xvfb: CPU
         time per second of wall time and peak RSS of the polybar process alone
         (not its children), after a warm-up; ipc.ini also floods polybar-msg and
         records the message round trip

Measurements are only worth comparing on a quiet machine, so it first waits
(up to --wait seconds) for the 1-minute load average per core to drop to
--max-load, and gives up otherwise; --force measures anyway and marks the
record "loaded". The load before and after is recorded either way. Results only
compare within one host: bench/compare.py never mixes hosts.

Build with: cmake -S . -B BUILD -DCMAKE_BUILD_TYPE=Release -DBUILD_BENCHMARKS=ON
-DBUILD_DOC=OFF && cmake --build BUILD --target all_benchmarks polybar polybar-msg
"""

import argparse
import datetime
import glob
import json
import os
import platform
import shutil
import signal
import socket
import statistics
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TIME_UNIT_NS = {"ns": 1.0, "us": 1e3, "ms": 1e6, "s": 1e9}


def log(msg):
    print(f"bench: {msg}", file=sys.stderr, flush=True)


# --- load -------------------------------------------------------------------


def load_per_core():
    return os.getloadavg()[0] / (os.cpu_count() or 1)


def wait_for_quiet(max_load, timeout, interval=10.0, probe=load_per_core, sleep=time.sleep):
    """Wait until probe() <= max_load. Returns (quiet, last load per core)."""
    deadline = time.monotonic() + timeout
    while True:
        load = probe()
        if load <= max_load:
            return True, load
        if time.monotonic() >= deadline:
            return False, load
        log(f"load {load:.2f}/core is above {max_load:.2f}; waiting")
        sleep(interval)


# --- micro ------------------------------------------------------------------


def parse_benchmark_json(data):
    """Google Benchmark JSON (with aggregates) -> {name: median ns per iteration}.

    Uses the median aggregate when there is one, else the single run.
    """
    out, plain = {}, {}
    for b in data.get("benchmarks", []):
        ns = b["real_time"] * TIME_UNIT_NS[b.get("time_unit", "ns")]
        if b.get("run_type") == "aggregate":
            if b.get("aggregate_name") == "median":
                out[b["run_name"]] = round(ns, 2)
        else:
            plain.setdefault(b.get("run_name", b["name"]), round(ns, 2))
    for name, ns in plain.items():
        out.setdefault(name, ns)
    return out


def run_micro(build, repetitions):
    results = {}
    binaries = sorted(glob.glob(os.path.join(build, "benchmarks", "bench.*")))
    if not binaries:
        raise SystemExit(f"bench: no bench.* binaries in {build}/benchmarks (build target all_benchmarks)")
    for exe in binaries:
        log(f"micro: {os.path.basename(exe)}")
        proc = subprocess.run(
            [exe, "--benchmark_format=json", f"--benchmark_repetitions={repetitions}",
             "--benchmark_report_aggregates_only=true"],
            check=True, capture_output=True, text=True)
        group = os.path.basename(exe)[len("bench."):]
        for name, ns in parse_benchmark_json(json.loads(proc.stdout)).items():
            results[f"{group}/{name}"] = ns
    return results


# --- e2e --------------------------------------------------------------------


def proc_cpu_seconds(pid):
    """utime + stime of pid itself (children excluded)."""
    with open(f"/proc/{pid}/stat") as f:
        fields = f.read().rsplit(")", 1)[1].split()
    ticks = os.sysconf("SC_CLK_TCK")
    return (int(fields[11]) + int(fields[12])) / ticks


def proc_peak_rss_kb(pid):
    with open(f"/proc/{pid}/status") as f:
        for line in f:
            if line.startswith("VmHWM:"):
                return int(line.split()[1])
    return 0


def free_display():
    for n in range(90, 200):
        if not os.path.exists(f"/tmp/.X11-unix/X{n}") and not os.path.exists(f"/tmp/.X{n}-lock"):
            return n
    raise SystemExit("bench: no free X display number")


class Xvfb:
    def __init__(self):
        if not shutil.which("Xvfb"):
            raise SystemExit("bench: Xvfb not found (apt install xvfb)")
        self.num = free_display()
        self.proc = subprocess.Popen(
            ["Xvfb", f":{self.num}", "-screen", "0", "1920x1080x24", "-nolisten", "tcp"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        sock = f"/tmp/.X11-unix/X{self.num}"
        for _ in range(100):
            if os.path.exists(sock):
                return
            time.sleep(0.05)
        self.stop()
        raise SystemExit("bench: Xvfb did not start")

    def stop(self):
        self.proc.terminate()
        self.proc.wait(timeout=10)


def ipc_flood(msg_bin, pid, seconds, env):
    """Send hook messages back to back for `seconds`; returns per-message ms."""
    times, i = [], 0
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        t = time.perf_counter()
        subprocess.run([msg_bin, "-p", str(pid), "action", f"#hook.hook.{i % 2}"],
                       env=env, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        times.append((time.perf_counter() - t) * 1000)
        i += 1
    return times


def run_e2e_config(polybar, msg_bin, config, duration, warmup):
    name = os.path.splitext(os.path.basename(config))[0]
    log(f"e2e: {name} ({warmup:g}s warm-up, {duration:g}s measured)")
    x = Xvfb()
    env = dict(os.environ, DISPLAY=f":{x.num}")
    env.pop("WAYLAND_DISPLAY", None)
    logfile = tempfile.NamedTemporaryFile(prefix=f"polybar-bench-{name}-", suffix=".log", delete=False)
    bar = subprocess.Popen([polybar, "-q", "-c", config, "bench"], env=env,
                           stdout=logfile, stderr=subprocess.STDOUT)
    try:
        time.sleep(warmup)
        if bar.poll() is not None:
            raise SystemExit(f"bench: polybar exited ({bar.returncode}) on {name}; see {logfile.name}")
        cpu0, t0 = proc_cpu_seconds(bar.pid), time.monotonic()
        result = {}
        if name == "ipc":
            times = ipc_flood(msg_bin, bar.pid, duration, env)
            result["ipc_msgs"] = len(times)
            result["ipc_msg_ms_median"] = round(statistics.median(times), 3)
        else:
            time.sleep(duration)
        cpu1, t1 = proc_cpu_seconds(bar.pid), time.monotonic()
        result["cpu_ms_per_s"] = round((cpu1 - cpu0) * 1000 / (t1 - t0), 3)
        result["peak_rss_kb"] = proc_peak_rss_kb(bar.pid)
        if bar.poll() is not None:
            raise SystemExit(f"bench: polybar exited during {name}; see {logfile.name}")
        return name, result
    finally:
        if bar.poll() is None:
            bar.send_signal(signal.SIGTERM)
            try:
                bar.wait(timeout=10)
            except subprocess.TimeoutExpired:
                bar.kill()
        x.stop()
        logfile.close()


# --- record -----------------------------------------------------------------


def git(*args):
    try:
        return subprocess.run(["git", "-C", ROOT, *args], check=True, capture_output=True,
                              text=True).stdout.strip()
    except (subprocess.CalledProcessError, FileNotFoundError):
        return ""


def describe_rev(git=git):
    """git describe, plus -dev for uncommitted changes outside submodule trees and
    bench/results/ (bench/remote.sh labels remote runs the same way)."""
    rev = git("describe", "--tags")
    if rev and git("diff-index", "--ignore-submodules=dirty", "--name-only", "HEAD", "--", ".",
                   ":(exclude)bench/results"):
        rev += "-dev"
    return rev


def write_record(out, record):
    """Append record as one JSON line, creating out's directory if it has one."""
    os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
    with open(out, "a") as f:
        f.write(json.dumps(record, sort_keys=True) + "\n")


def cpu_model():
    try:
        with open("/proc/cpuinfo") as f:
            for line in f:
                if line.startswith("model name"):
                    return line.split(":", 1)[1].strip()
    except OSError:
        pass
    return platform.processor()


def build_type(build):
    try:
        with open(os.path.join(build, "CMakeCache.txt")) as f:
            for line in f:
                if line.startswith("CMAKE_BUILD_TYPE:"):
                    return line.split("=", 1)[1].strip()
    except OSError:
        pass
    return ""


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--build", required=True, help="CMake build directory (Release, BUILD_BENCHMARKS=ON)")
    ap.add_argument("--only", choices=["micro", "e2e"], help="run one layer")
    ap.add_argument("--configs", nargs="*", help="e2e configs (default bench/configs/*.ini)")
    ap.add_argument("--duration", type=float, default=10, help="e2e measured seconds per config")
    ap.add_argument("--warmup", type=float, default=2, help="e2e seconds before measuring")
    ap.add_argument("--repetitions", type=int, default=5, help="micro repetitions (median kept)")
    ap.add_argument("--max-load", type=float, default=0.25, help="1-min load average per core to wait for")
    ap.add_argument("--wait", type=float, default=300, help="seconds to wait for a quiet machine")
    ap.add_argument("--force", action="store_true", help="measure on a loaded machine (record says so)")
    ap.add_argument("--rev", help="revision label (default: git describe)")
    ap.add_argument("--commit", help="commit (default: git rev-parse HEAD)")
    ap.add_argument("--host", default=socket.gethostname().split(".")[0])
    ap.add_argument("--out", help="results file (default bench/results/<host>.jsonl)")
    args = ap.parse_args(argv)

    build = os.path.abspath(args.build)
    quiet, load_before = wait_for_quiet(args.max_load, args.wait)
    if not quiet and not args.force:
        log(f"load stayed at {load_before:.2f}/core (limit {args.max_load:.2f}); not measuring. "
            "Stop what is running, raise --max-load, or --force")
        return 2

    record = {
        "rev": args.rev or describe_rev(),
        "commit": args.commit or git("rev-parse", "HEAD"),
        "date": datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds"),
        "host": args.host,
        "cpu": cpu_model(),
        "nproc": os.cpu_count(),
        "build_type": build_type(build),
        "load_before": round(load_before, 2),
        "loaded": not quiet,
    }
    if args.only != "e2e":
        record["micro"] = run_micro(build, args.repetitions)
    if args.only != "micro":
        polybar = os.path.join(build, "bin", "polybar")
        msg_bin = os.path.join(build, "bin", "polybar-msg")
        configs = args.configs or sorted(glob.glob(os.path.join(ROOT, "bench", "configs", "*.ini")))
        record["e2e"] = dict(run_e2e_config(polybar, msg_bin, c, args.duration, args.warmup) for c in configs)
    record["load_after"] = round(load_per_core(), 2)

    out = args.out or os.path.join(ROOT, "bench", "results", f"{args.host}.jsonl")
    write_record(out, record)
    shown = os.path.relpath(out, ROOT)
    log(f"recorded {record['rev']} in {os.path.abspath(out) if shown.startswith('..') else shown}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
