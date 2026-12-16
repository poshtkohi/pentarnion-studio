"""Run Studio's exact quaternion proofs in clean directories without reference data."""

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


PROJECT = Path(__file__).resolve().parent.parent
TRIG = "01-cubic-trigonometric-symbolic-verification.p"
ELLIPTIC = "02-cubic-elliptic-symbolic-verification.p"
SINE = "03-quaternion-sine-symbolic-verification.p"
HALF_ANGLE = "tests/trigonometric-half-angle-reference.p"
ELLIPTIC_IDEAL = "tests/elliptic-ideal-reference.p"
BACKEND = "tests/check-symbolic-backend.p"
COMPONENTS = ("1", "i", "j", "k")


def locate(tool):
    if path := shutil.which(tool):
        return str(Path(path).resolve())
    candidate = Path(tool).resolve()
    if candidate.is_file():
        return str(candidate)
    raise FileNotFoundError(f"Cannot find {tool!r}. Supply the executable path.")


class SymbolicVerificationTests(unittest.TestCase):
    def execute(self, filename, parse_only=False, replacement=None):
        path = PROJECT / filename
        with tempfile.TemporaryDirectory(prefix="penta-quaternion-proof-") as directory:
            target = Path(directory) / path.name
            if replacement is None:
                shutil.copyfile(path, target)
            else:
                source = path.read_text(encoding="utf-8")
                old, new = replacement
                self.assertEqual(source.count(old), 1, f"mutation anchor in {filename}")
                target.write_text(source.replace(old, new, 1), encoding="utf-8")
            tool = self.checker if parse_only else self.runner
            return subprocess.run([tool, "--language-version", "0.2", "--", target.name],
                                  cwd=directory, text=True, encoding="utf-8", errors="replace",
                                  capture_output=True, timeout=90, check=False)

    def proof(self, result, label, status="proved"):
        prefix = f"PROOF {label} "
        actual = [line for line in result.stdout.splitlines() if line.startswith(prefix)]
        self.assertEqual(actual, [prefix + status], result.stdout + result.stderr)

    def has_line(self, result, line):
        self.assertIn(line, result.stdout.splitlines(), result.stdout + result.stderr)

    def passes(self, filename, success_line):
        static = self.execute(filename, parse_only=True)
        self.assertEqual(static.returncode, 0, static.stdout + static.stderr)
        result = self.execute(filename)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.has_line(result, success_line)
        self.assertNotRegex(result.stdout, r"(?m)^(?:FAIL|INCOMPLETE)\b|^PROOF .* unknown\s*$")
        return result

    def hamilton(self, result, *groups):
        for group in groups:
            for component in COMPONENTS:
                with self.subTest(group=group, component=component):
                    self.proof(result, f"{group} {component}")

    def test_trigonometric_direct_and_half_angle_agree(self):
        result = self.passes(TRIG, "PASS EXACT cubic trigonometric")
        original = self.passes(HALF_ANGLE, "PASS cubic trigonometric")
        for proof_result in (result, original):
            self.hamilton(proof_result, "residual", "initial", "closure")
            self.proof(proof_result, "altered product order is zero at witness", "disproved")
        self.hamilton(original, "square", "closed-form chart", "chart extension", "period")
        for column in COMPONENTS:
            self.hamilton(result, f"Jacobian column {column}")
        for label in ("unit circle bound", "positive lower bound identity", "period cosine",
                      "period sine", "return determines h", "return determines sine"):
            self.proof(result, label)
        self.has_line(result, "DOMAIN real t, h >= 2-sqrt(2) > 0")
        self.has_line(result, "PERIOD least positive return 2*pi from component recovery and exact closure")

    def test_elliptic_direct_and_ideal_agree(self):
        result = self.passes(ELLIPTIC, "PASS EXACT cubic elliptic")
        original = self.passes(ELLIPTIC_IDEAL, "PASS cubic elliptic")
        for proof_result in (result, original):
            self.hamilton(proof_result, "residual", "initial", "closure")
            self.proof(proof_result, "negative changed constant i coefficient", "disproved")
            self.has_line(proof_result, "DOMAIN exact root bracket 5<sqrt(26)<6")
            self.has_line(proof_result, "DOMAIN b>0, 0<m<1, r>=b, n>0, omega>0, dt/dphi>0")
            self.has_line(proof_result, "PROOF first positive return phi=2*pi proved from the k and i components")
            self.has_line(proof_result, "PERIOD exact: integral from 0 to 2*pi of r/(omega*n) dphi")
        for column in COMPONENTS:
            self.hamilton(result, f"Jacobian column {column}")
        for root in ("sqrt(26)", "n", "omega"):
            self.proof(result, f"principal root {root}")
        self.proof(result, "half-turn i sign")
        self.proof(result, "changed coefficient witness equals -48")

    def test_quaternion_sine(self):
        result = self.passes(SINE, "PASS EXACT quaternion sine")
        self.hamilton(result, "rhs", "initial", "basis I squared", "basis J squared", "basis K squared",
                      "basis I J", "basis I K", "basis J K", "basis I J anticommutator",
                      "basis I K anticommutator", "basis J K anticommutator", "imaginary square",
                      "analytic sine multiplication", "analytic cosine multiplication",
                      "analytic sine initial", "analytic cosine initial", "sine decomposition")
        for group in ("invariant", "angle rate numerator", "quadrature time chain", "quadrature phase chain",
                      "analytic sine scalar derivative", "analytic sine imaginary derivative",
                      "analytic cosine scalar derivative", "analytic cosine imaginary derivative",
                      "real continuation sinh slope", "real continuation value"):
            self.proof(result, group)
        for column in COMPONENTS:
            self.hamilton(result, f"Jacobian column {column}", f"Real Jacobian column {column}")
        self.proof(result, "negative product order", "disproved")
        self.assertIn("Y>0 and G!=0", result.stdout)
        self.assertIn("R>0", result.stdout)
        self.assertIn("r=0 continuation", result.stdout)
        self.assertRegex(result.stdout, r"(?m)^NUMERICAL ONLY .*closure$")

    def test_backend_guards_and_certificates(self):
        result = self.execute(BACKEND)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.has_line(result, "PASS symbolic backend")
        self.has_line(result, "GUARD rational x != 1")
        for group in ("rational derivative", "polynomial remainder", "exact radical", "analytic derivative"):
            self.proof(result, group)
        self.proof(result, "reversed product", "disproved")
        self.proof(result, "approximate zero", "unknown")

    def rejects(self, filename, mutation, evidence_pattern):
        parsed = self.execute(filename, parse_only=True, replacement=mutation)
        self.assertEqual(parsed.returncode, 0, parsed.stdout + parsed.stderr)
        result = self.execute(filename, replacement=mutation)
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertRegex(result.stdout + result.stderr, evidence_pattern)
        self.assertNotRegex(result.stdout, r"(?m)^PASS\b")

    def test_trigonometric_wrong_jacobian_order_fails(self):
        self.rejects(TRIG, ("symbolic_element ds = v*q+q*v;", "symbolic_element ds = v*q+v*q;"),
                     r"(?m)^PROOF Jacobian column [1ijk] [1ijk] (?:disproved|unknown)$")

    def test_trigonometric_wrong_order_fails(self):
        self.rejects(TRIG, ("symbolic_element F = A+B*Q", "symbolic_element F = A+Q*B"),
                     r"(?m)^PROOF residual [1ijk] (?:disproved|unknown)$")

    def test_trigonometric_approximate_coefficient_fails(self):
        self.rejects(TRIG, ("3025/180;", "approx(16.8055555555556);"),
                     r"error R2560: Exact matrix text requires closed exact scalar entries")

    def test_trigonometric_zero_denominator_fails(self):
        self.rejects(TRIG, ("symbolic h = 2+cos(t)-sin(t);", "symbolic h = symexact(0);"),
                     r"(?i)0 cannot satisfy nonzero|(?:denominator|division by) .*zero")

    def test_elliptic_wrong_jacobian_order_fails(self):
        self.rejects(ELLIPTIC, ("symbolic_element ds = v*q+q*v;", "symbolic_element ds = v*q+v*q;"),
                     r"(?m)^PROOF Jacobian column [1ijk] [1ijk] (?:disproved|unknown)$")

    def test_elliptic_wrong_coefficient_fails(self):
        self.rejects(ELLIPTIC, ("[0;-24;-10;0]", "[0;24;-10;0]"),
                     r"(?m)^PROOF residual [1ijk] (?:disproved|unknown)$")

    def test_elliptic_wrong_scalar_component_fails(self):
        self.rejects(ELLIPTIC, ("symfromcomponents([1+x;y;z;w],H)", "symfromcomponents([x;y;z;w],H)"),
                     r"(?m)^PROOF (?:residual [1ijk]|initial 1) (?:disproved|unknown)$")

    def test_elliptic_missing_time_scaling_fails(self):
        self.rejects(ELLIPTIC, ("timed_derivative=(omega*n/r)*dQ;", "timed_derivative=dQ;"),
                     r"(?m)^PROOF residual [1ijk] (?:disproved|unknown)$")

    def test_elliptic_negative_radical_branch_fails(self):
        self.rejects(ELLIPTIC, ("symbolic n=sqrt(1-m*s^2);", "symbolic n=-sqrt(1-m*s^2);"),
                     r"(?m)^PROOF principal root n (?:disproved|unknown)$")

    def test_sine_wrong_jacobian_order_fails(self):
        self.rejects(SINE, ("ds*state+sine_state*direction", "state*ds+sine_state*direction"),
                     r"(?m)^PROOF Jacobian column [1ijk] [1ijk] (?:disproved|unknown)$")

    def test_sine_missing_radial_derivative_fails(self):
        self.rejects(SINE, ("db*h_state+beta_h*w", "beta_h*w"),
                     r"(?m)^PROOF Jacobian column [1ijk] [1ijk] (?:disproved|unknown)$")

    def test_sine_wrong_real_axis_jacobian_fails(self):
        self.rejects(SINE, ("slope*(I*w)", "slope*(w*I)"),
                     r"(?m)^PROOF Real Jacobian column [ijk] [ijk] (?:disproved|unknown)$")

    def test_sine_wrong_order_fails(self):
        self.rejects(SINE, ("actual_rhs = I*((-pi_exact)*one+q+sine_q*q);",
                            "actual_rhs = ((-pi_exact)*one+q+sine_q*q)*I;"),
                     r"(?m)^PROOF rhs [ijk] (?:disproved|unknown)$")

    def test_unknown_status_cannot_certify(self):
        self.rejects(BACKEND, ('assert(approximate_status=="unknown");', 'assert(approximate_status=="proved");'),
                     r"(?m)^PROOF approximate zero unknown$")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--penta-run", default=os.getenv("PENTA_RUN", "penta-run"))
    parser.add_argument("--penta-check", default=os.getenv("PENTA_CHECK", "penta-check"))
    args = parser.parse_args()
    SymbolicVerificationTests.runner = locate(args.penta_run)
    SymbolicVerificationTests.checker = locate(args.penta_check)
    unittest.main(argv=[__file__], verbosity=2)
