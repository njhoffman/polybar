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


if __name__ == "__main__":
    unittest.main()
