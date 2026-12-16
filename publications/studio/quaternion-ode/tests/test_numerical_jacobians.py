"""Run the supplementary Studio ODEs and verify their full state Jacobian checks."""

import argparse
import csv
import math
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest


PROJECT = Path(__file__).resolve().parents[1]
ELLIPTIC = "02-cubic-elliptic.p"
SINE = "03-quaternion-sine.p"
LIMIT = 1e-12


class NumericalJacobianTests(unittest.TestCase):
    runner = os.getenv("PENTA_RUN", "penta-run")

    def setUp(self):
        directory = tempfile.TemporaryDirectory(prefix="quaternion-jacobian-")
        self.addCleanup(directory.cleanup)
        self.work = Path(directory.name)
        (self.work / "figures").mkdir()
        shutil.copytree(PROJECT / "reference", self.work / "reference")

    def run_script(self, filename, group=0, mutation=None):
        source = (PROJECT / filename).read_text(encoding="utf-8")
        if group:
            # Change only the sample selector in a temporary copy.
            selector = "integer jacobian_group = 0;"
            self.assertEqual(source.count(selector), 1)
            source = source.replace(selector, f"integer jacobian_group = {group};")
        if mutation:
            old, new = mutation
            self.assertEqual(source.count(old), 1)
            source = source.replace(old, new)
        (self.work / filename).write_text(source, encoding="utf-8")
        result = subprocess.run(
            [self.runner, "--headless-figures", "--language-version", "0.2", "--", filename],
            cwd=self.work, text=True, encoding="utf-8", errors="replace",
            capture_output=True, timeout=180, check=False,
        )
        output = result.stdout + result.stderr
        if mutation:
            self.assertEqual(result.returncode, 1, output)
            self.assertIn("R1922", output)
            self.assertNotIn("PASS", output)
            return
        self.assertEqual(result.returncode, 0, output)
        self.assertRegex(output, r"BDF Jacobian calls standard [1-9]\d* tighter [1-9]\d*")
        return output

    def check_samples(self, filename, reference, indices):
        with (self.work / "reference" / reference).open(newline="") as stream:
            times = [float(row[0]) for row in csv.reader(stream)]
        self.assertEqual(len(times), 241)
        for folder in (self.work, PROJECT):
            with (folder / filename).open(newline="") as stream:
                rows = csv.reader(stream)
                self.assertEqual(next(rows), ["time", "max_abs_entry_error"])
                samples = list(rows)
            self.assertEqual(len(samples), len(indices))
            for (time, error), index in zip(samples, indices):
                self.assertTrue(math.isclose(float(time), times[index], rel_tol=1e-14))
                self.assertTrue(0 <= float(error) < LIMIT, (filename, time, error))

    def test_elliptic_jacobian(self):
        self.run_script(ELLIPTIC)
        self.check_samples("elliptic-jacobian.csv", "elliptic-reference.csv", range(0, 240, 10))

    def test_sine_jacobian(self):
        for group, real_state in enumerate((0.75, 0.0, -1.25)):
            with self.subTest(group=group):
                output = self.run_script(SINE, group)
                self.check_samples(f"sine-jacobian-{group}.csv", "quaternion-sine-reference.csv",
                                   range(10 * group, 240, 30))
                axis = re.search(r"Real-axis Jacobian at x (\S+) maximum absolute entry error (\S+)", output)
                self.assertIsNotNone(axis, output)
                self.assertEqual(float(axis[1]), real_state)
                self.assertTrue(0 <= float(axis[2]) < LIMIT)

    def test_reject_elliptic_product_order(self):
        self.run_script(ELLIPTIC, mutation=("h*q + q*h", "h*q + h*q"))

    def test_reject_sine_product_order(self):
        self.run_script(SINE, mutation=("ds*point + sine_value*d", "point*ds + sine_value*d"))

    def test_reject_sine_real_derivative(self):
        self.run_script(SINE, mutation=("1.0+sin(x)+x*cos(x)", "1.0+sin(x)"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--penta-run", default=NumericalJacobianTests.runner)
    args = parser.parse_args()
    runner = shutil.which(args.penta_run)
    if not runner:
        parser.error("Cannot find penta-run. Supply its path with --penta-run.")
    NumericalJacobianTests.runner = str(Path(runner).resolve())
    unittest.main(argv=[__file__], verbosity=2)
