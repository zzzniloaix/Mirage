"""Tests of eval/linux_ci/rerun_verdict.py (docs/DECISIONS.md D-145).

python3 -I -B -m unittest discover -s eval/linux_ci/tests -v
"""

import contextlib
import importlib.util
import io
import json
import os
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location(
    "rerun_verdict", os.path.join(HERE, "..", "rerun_verdict.py"))
rerun_verdict = importlib.util.module_from_spec(spec)
spec.loader.exec_module(rerun_verdict)


def write(path, obj):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        json.dump(obj, f)


def rerun(root, *, ran=True, timed_out=False, delta_status="PASS", with_delta=True,
          identical=False, ladder_status="FAIL"):
    """A rerun directory with the reports of the default rerun, as small as
    the verdict reads them."""
    write(os.path.join(root, "run_all.json"), {
        "steps": [
            {"name": "defaults-300", "ran": ran,
             "comparison": {"what": "scores", "identical": identical}},
            {"name": "ladder-300", "ran": True,
             "comparison": {"what": "the check", "identical": identical}},
        ],
        "commands": [{"step": "defaults-300", "exit_code": 0, "timed_out": timed_out,
                      "error": None}],
    })
    run = os.path.join(root, "consistency", "defaults-300", "plain")
    if with_delta:
        write(os.path.join(run, "delta.json"), {
            "tool": "eval/consistency/run_delta.py", "status": delta_status,
            "pairs_total": 1,
            "pairs_failed": [] if delta_status == "PASS" else ["gear1_vs_gear5"],
            "pairs": [{"pair": "gear1_vs_gear5", "max_abs": 4.9e-07}],
        })
        # A pair's own report has the same name and is not a run's.
        write(os.path.join(run, "gear1_vs_gear5", "delta.json"),
              {"tool": "eval/consistency/run_delta.py", "status": "FAIL"})
    write(os.path.join(root, "consistency", "ladder-300", "top-rung", "check.json"), {
        "tool": "eval/consistency/ladder_check.py", "status": ladder_status,
        "pairs": [{"differing": ["alignment"], "differing_frames": 0}],
    })


def verdict(root):
    out = io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(io.StringIO()):
        status = rerun_verdict.main(["rerun_verdict.py", root])
    return status, out.getvalue()


class Verdict(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = self.tmp.name

    def tearDown(self):
        self.tmp.cleanup()

    def test_scores_that_differ_from_the_committed_ones_pass(self):
        rerun(self.root)
        status, text = verdict(self.root)
        self.assertEqual(status, 0)
        self.assertIn("rerun verdict (D-145): PASS", text)
        self.assertIn("step defaults-300: not as committed", text)
        self.assertIn("ladder_check.py FAIL; keys that differ: alignment; frames that differ: 0",
                      text)

    def test_everything_as_committed_passes_and_lists_nothing(self):
        rerun(self.root, identical=True, ladder_status="PASS")
        status, text = verdict(self.root)
        self.assertEqual(status, 0)
        self.assertNotIn("listed, not counted", text)

    def test_mirage_unequal_to_ffmpeg_fails(self):
        rerun(self.root, delta_status="FAIL")
        status, text = verdict(self.root)
        self.assertEqual(status, 1)
        self.assertIn("failed: Mirage against FFmpeg on this machine", text)
        self.assertIn("gear1_vs_gear5", text)

    def test_a_step_that_did_not_run_fails(self):
        rerun(self.root, ran=False)
        self.assertEqual(verdict(self.root)[0], 1)

    def test_a_command_that_timed_out_fails(self):
        rerun(self.root, timed_out=True)
        self.assertEqual(verdict(self.root)[0], 1)

    def test_no_comparison_with_ffmpeg_fails(self):
        rerun(self.root, with_delta=False)
        status, text = verdict(self.root)
        self.assertEqual(status, 1)
        self.assertIn("no comparison of Mirage with FFmpeg", text)

    def test_no_reports_is_status_2(self):
        self.assertEqual(verdict(self.root)[0], 2)


if __name__ == "__main__":
    unittest.main()
