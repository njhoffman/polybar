#!/usr/bin/env python3
"""Tests for bench/run.py and bench/compare.py (no polybar build needed).

  python3 -m unittest bench/test_bench.py
"""

import json
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import compare  # noqa: E402
import run  # noqa: E402


class ParseBenchmarkJson(unittest.TestCase):
    def test_median_aggregate_in_ns(self):
        data = {"benchmarks": [
            {"name": "BM_a_mean", "run_name": "BM_a", "run_type": "aggregate",
             "aggregate_name": "mean", "real_time": 9.0, "time_unit": "us"},
            {"name": "BM_a_median", "run_name": "BM_a", "run_type": "aggregate",
             "aggregate_name": "median", "real_time": 2.5, "time_unit": "us"},
        ]}
        self.assertEqual(run.parse_benchmark_json(data), {"BM_a": 2500.0})

    def test_single_run_without_aggregates(self):
        data = {"benchmarks": [
            {"name": "BM_b/64", "run_name": "BM_b/64", "run_type": "iteration",
             "real_time": 12.345, "time_unit": "ns"},
        ]}
        self.assertEqual(run.parse_benchmark_json(data), {"BM_b/64": 12.35})

    def test_empty(self):
        self.assertEqual(run.parse_benchmark_json({}), {})


class WaitForQuiet(unittest.TestCase):
    def test_quiet_at_once(self):
        self.assertEqual(run.wait_for_quiet(0.5, 10, probe=lambda: 0.1, sleep=lambda s: None), (True, 0.1))

    def test_waits_for_the_load_to_drop(self):
        loads = iter([2.0, 1.0, 0.2])
        slept = []
        quiet, load = run.wait_for_quiet(0.5, 60, probe=lambda: next(loads), sleep=slept.append)
        self.assertEqual((quiet, load), (True, 0.2))
        self.assertEqual(len(slept), 2)

    def test_gives_up_after_the_timeout(self):
        self.assertEqual(run.wait_for_quiet(0.5, 0, probe=lambda: 3.0, sleep=lambda s: None), (False, 3.0))


class DescribeRev(unittest.TestCase):
    def fake(self, changed):
        return lambda *a: "v1-nh.2" if a[0] == "describe" else changed

    def test_clean(self):
        self.assertEqual(run.describe_rev(self.fake("")), "v1-nh.2")

    def test_changed_files_mark_dev(self):
        self.assertEqual(run.describe_rev(self.fake("TODO.md")), "v1-nh.2-dev")

    def test_ignores_submodule_dirtiness(self):
        # the flag is what keeps a submodule's own edits out of the label
        calls = []
        run.describe_rev(lambda *a: calls.append(a) or "")
        self.assertEqual(calls, [("describe", "--tags")])
        calls.clear()
        run.describe_rev(lambda *a: calls.append(a) or "v1")
        self.assertIn("--ignore-submodules=dirty", calls[1])
        # results waiting to be committed are not a code change
        self.assertIn(":(exclude)bench/results", calls[1])


class WriteRecord(unittest.TestCase):
    def test_bare_filename_and_nested_dir(self):
        with tempfile.TemporaryDirectory() as d:
            cwd = os.getcwd()
            os.chdir(d)
            try:
                run.write_record("last.jsonl", {"rev": "a"})
                run.write_record("last.jsonl", {"rev": "b"})
                run.write_record(os.path.join("x", "y", "h.jsonl"), {"rev": "c"})
                with open("last.jsonl") as f:
                    self.assertEqual([json.loads(l)["rev"] for l in f], ["a", "b"])
                self.assertTrue(os.path.exists(os.path.join("x", "y", "h.jsonl")))
            finally:
                os.chdir(cwd)


def record(rev, commit, micro=None, e2e=None, **extra):
    return dict(rev=rev, commit=commit, date="2026-11-27T00:00:00+00:00", micro=micro or {},
                e2e=e2e or {}, build_type="Release", **extra)


class Compare(unittest.TestCase):
    def test_verdicts_lower_is_better(self):
        base = record("a", "1" * 40, micro={"x": 100.0, "y": 100.0, "z": 100.0})
        head = record("b", "2" * 40, micro={"x": 80.0, "y": 103.0, "z": 120.0})
        rows = {r[0]: r for r in compare.compare(base, head, 5.0)}
        self.assertEqual(rows["micro/x"][4], "better")
        self.assertEqual(rows["micro/y"][4], "~")
        self.assertEqual(rows["micro/z"][4], "WORSE")
        self.assertAlmostEqual(rows["micro/z"][3], 20.0)

    def test_ipc_msgs_higher_is_better(self):
        base = record("a", "1" * 40, e2e={"ipc": {"ipc_msgs": 1000, "cpu_ms_per_s": 10.0}})
        head = record("b", "2" * 40, e2e={"ipc": {"ipc_msgs": 1500, "cpu_ms_per_s": 10.0}})
        rows = {r[0]: r for r in compare.compare(base, head, 5.0)}
        self.assertEqual(rows["e2e/ipc/ipc_msgs"][4], "better")
        self.assertEqual(rows["e2e/ipc/cpu_ms_per_s"][4], "~")

    def test_new_and_gone_metrics(self):
        rows = {r[0]: r for r in compare.compare(record("a", "1", micro={"old": 1.0}),
                                                 record("b", "2", micro={"new": 1.0}), 5.0)}
        self.assertEqual(rows["micro/old"][4], "gone")
        self.assertEqual(rows["micro/new"][4], "new")

    def test_newest_two_distinct_commits(self):
        recs = [record("a", "1"), record("b", "2"), record("b", "2", note="rerun")]
        base, head = compare.newest_two(recs)
        self.assertEqual((base["rev"], head["rev"]), ("a", "b"))
        self.assertEqual(head.get("note"), "rerun")

    def test_find_by_rev_or_commit_prefix(self):
        recs = [record("v1-nh.1", "abcdef1234" + "0" * 30), record("v1-nh.2", "1234567" + "0" * 33)]
        self.assertEqual(compare.find(recs, "v1-nh.1")["rev"], "v1-nh.1")
        self.assertEqual(compare.find(recs, "1234567")["rev"], "v1-nh.2")
        with self.assertRaises(SystemExit):
            compare.find(recs, "abc")

    def test_main_fails_on_regression_only_when_asked(self):
        with tempfile.TemporaryDirectory() as d:
            path = os.path.join(d, "h.jsonl")
            with open(path, "w") as f:
                f.write(json.dumps(record("a", "1", micro={"x": 100.0})) + "\n")
                f.write(json.dumps(record("b", "2", micro={"x": 150.0}, loaded=True)) + "\n")
            with open(os.devnull, "w") as null:
                stdout, sys.stdout = sys.stdout, null
                try:
                    self.assertEqual(compare.main(["--results", path]), 0)
                    self.assertEqual(compare.main(["--results", path, "--fail-on-regression"]), 1)
                finally:
                    sys.stdout = stdout


class ProcCpuSeconds(unittest.TestCase):
    def fake_proc(self, d, schedstats, stat=None):
        for tid, line in schedstats.items():
            os.makedirs(os.path.join(d, "42", "task", tid))
            with open(os.path.join(d, "42", "task", tid, "schedstat"), "w") as f:
                f.write(line)
        if stat is not None:
            os.makedirs(os.path.join(d, "42"), exist_ok=True)
            with open(os.path.join(d, "42", "stat"), "w") as f:
                f.write(stat)

    def test_sums_every_thread_in_ns(self):
        with tempfile.TemporaryDirectory() as d:
            self.fake_proc(d, {"42": "1500000 99 3\n", "43": "250 7 1\n", "44": "0 0 0\n"})
            self.assertAlmostEqual(run.proc_cpu_seconds(42, proc=d), 0.00150025)

    def test_unreadable_thread_is_skipped(self):
        with tempfile.TemporaryDirectory() as d:
            self.fake_proc(d, {"42": "1000 0 0\n", "43": ""})
            self.assertAlmostEqual(run.proc_cpu_seconds(42, proc=d), 1e-6)

    def test_falls_back_to_stat_ticks(self):
        with tempfile.TemporaryDirectory() as d:
            # comm with a space and a ")" in it; utime 30, stime 20 ticks
            fields = ["S"] + ["0"] * 10 + ["30", "20"] + ["0"] * 10
            self.fake_proc(d, {}, stat="42 (a b) c) " + " ".join(fields) + "\n")
            ticks = os.sysconf("SC_CLK_TCK")
            self.assertAlmostEqual(run.proc_cpu_seconds(42, proc=d), 50 / ticks)


class AbMode(unittest.TestCase):
    def test_order_alternates_abba(self):
        self.assertEqual(run.ab_order(4), [("a", "b"), ("b", "a"), ("a", "b"), ("b", "a")])

    def test_summary_is_median_of_per_round_ratios(self):
        # round 2 is slow for both: the per-round ratio stays 1.1 throughout
        rows = run.ab_summary({"x": [100.0, 200.0, 100.0], "only_a": [1.0]},
                              {"x": [110.0, 220.0, 110.0], "only_b": [1.0]})
        self.assertEqual(len(rows), 1)
        name, a, b, ratio = rows[0]
        self.assertEqual((name, a, b), ("x", 100.0, 110.0))
        self.assertAlmostEqual(ratio, 1.1)

    def test_run_alternates_builds_and_skips_unshared_binaries(self):
        with tempfile.TemporaryDirectory() as d:
            for build, names in (("a", ["bench.p", "bench.q"]), ("b", ["bench.p"])):
                os.makedirs(os.path.join(d, build, "benchmarks"))
                for n in names:
                    open(os.path.join(d, build, "benchmarks", n), "w").close()
            calls, logs = [], []

            def fake_run(exe, repetitions, cpu):
                side = os.path.basename(os.path.dirname(os.path.dirname(exe)))
                calls.append((side, cpu))
                return {"p/BM": 100.0 if side == "a" else 90.0}

            rows = run.run_ab(os.path.join(d, "a"), os.path.join(d, "b"), 2, 1, 3,
                              run=fake_run, log=logs.append)
            self.assertEqual(calls, [("a", 3), ("b", 3), ("b", 3), ("a", 3)])
            self.assertTrue(any("bench.q" in m for m in logs))
            self.assertEqual(rows, [("p/BM", 100.0, 90.0, 0.9)])

    def test_format(self):
        out = run.format_ab([("p/BM", 100.0, 90.0, 0.9)], "/a", "/b").splitlines()
        self.assertEqual(out[:2], ["A = /a", "B = /b"])
        self.assertIn("B/A", out[2])
        self.assertTrue(out[4].startswith("p/BM") and out[4].endswith("0.900"))


if __name__ == "__main__":
    unittest.main()
