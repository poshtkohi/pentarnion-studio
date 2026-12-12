"""Compare the native six-word CSV with an independent exact A_1 calculation.

Run with Python 3.8+ and optionally supply the CSV path. All algebra and
directional derivatives below use rational pairs representing a + b*sqrt(2).
"""

import argparse
import csv
from dataclasses import dataclass
from decimal import Decimal, InvalidOperation, localcontext
from fractions import Fraction
import math
from pathlib import Path
import sys


@dataclass(frozen=True)
class Q2:
    a: Fraction = Fraction(0)
    b: Fraction = Fraction(0)

    def __add__(self, other):
        return Q2(self.a + other.a, self.b + other.b)

    def __neg__(self):
        return Q2(-self.a, -self.b)

    def __mul__(self, other):
        return Q2(self.a * other.a + 2 * self.b * other.b,
                  self.a * other.b + self.b * other.a)

    def decimal(self):
        a = Decimal(self.a.numerator) / Decimal(self.a.denominator)
        b = Decimal(self.b.numerator) / Decimal(self.b.denominator)
        return a + b * Decimal(2).sqrt()


ZERO, ONE = Q2(), Q2(1)
HALF_ROOT = Q2(0, Fraction(1, 2))
BASIS = [tuple(ONE if i == j else ZERO for j in range(5)) for i in range(5)]
HEADER = ("word", "component", "value", "d_w", "d_x", "d_y", "d_z", "d_u")
TOLERANCE = Decimal("1e-12")


def multiplication_table():
    # Basis order: 1, i, j, k, ell. The real unit commutes with every element.
    terms = {}
    for i in range(5):
        terms[0, i] = terms[i, 0] = ((i, ONE),)
    for i in range(1, 5):
        terms[i, i] = ((0, -ONE),)
    # e_left*e_right = factor*(e_first + e_second).
    for left, right, first, second, factor in (
        (1, 2, 3, 4, HALF_ROOT), (2, 3, 1, 4, HALF_ROOT),
        (3, 1, 2, 4, HALF_ROOT), (1, 4, 2, 3, -HALF_ROOT),
        (2, 4, 1, 3, -HALF_ROOT), (3, 4, 1, 2, -HALF_ROOT),
    ):
        terms[left, right] = ((first, factor), (second, factor))
        terms[right, left] = ((first, -factor), (second, -factor))
    return terms


TABLE = multiplication_table()


def product(x, y):
    result = [ZERO] * 5
    for i, a in enumerate(x):
        for j, b in enumerate(y):
            if a != ZERO and b != ZERO:
                ab = a * b
                for k, factor in TABLE[i, j]:
                    result[k] = result[k] + ab * factor
    return tuple(result)


def words(c, x, y):
    # W_r(c,p) = B_r(c,p,p). Keep the two occurrences of p in separate slots.
    cx, xy, xc, cy, yc = product(c, x), product(x, y), product(x, c), product(c, y), product(y, c)
    return (product(cx, y), product(c, xy), product(xc, y),
            product(x, cy), product(xy, c), product(x, yc))


def signed_sum(values):
    return sum((value if i % 2 == 0 else -value for i, value in enumerate(values)), ZERO)


def exact_reference():
    c = BASIS[1]
    p = (ONE, ZERO, ZERO, ONE, ONE)
    values = words(c, p, p)
    columns = []
    for e in BASIS:
        # Differentiate B(c,p,p) along e by bilinearity in its last two slots.
        dx, dy = words(c, e, p), words(c, p, e)
        columns.append([tuple(a + b for a, b in zip(left, right))
                        for left, right in zip(dx, dy)])
    pairs = ((1, -2), (0, -2), (-1, 0), (1, 0), (0, 2), (-1, 2))
    for i, ((scalar, j), value) in enumerate(zip(pairs, values), start=1):
        if (value[0], value[2]) != (Q2(0, scalar), Q2(0, j)):
            raise ValueError(f"Exact scalar/j pair disagrees with the published table for word {i}.")
    rows = {(r+1, i): (values[r][i], *(column[r][i] for column in columns))
            for r in range(6) for i in range(5)}
    for i in range(5):
        for col in range(6):
            if signed_sum(rows[r, i][col] for r in range(1, 7)) != ZERO:
                raise ValueError(f"Exact alternating identity failed for component {i}, {HEADER[col+2]}.")
    return rows


def read_native(path):
    rows = {}
    with path.open(newline="", encoding="utf-8-sig") as stream:
        for line, fields in enumerate(csv.reader(stream), start=1):
            fields = tuple(field.strip() for field in fields)
            if line == 1 and fields == HEADER:
                continue
            if len(fields) != 8:
                raise ValueError(f"CSV line {line}: expected eight columns, got {len(fields)}.")
            try:
                indices = tuple(Decimal(field) for field in fields[:2])
                if any(not x.is_finite() or x != x.to_integral_value() for x in indices):
                    raise ValueError("word and component indices must be finite integers")
                if not (1 <= indices[0] <= 6 and 0 <= indices[1] <= 4):
                    raise ValueError("word must be 1..6 and component 0..4")
                key = tuple(map(int, indices))
                values = tuple(float(field) for field in fields[2:])
                if not all(math.isfinite(x) for x in values):
                    raise ValueError("all six measurements must be finite binary64 values")
                if key in rows:
                    raise ValueError(f"duplicate word/component {key}")
                rows[key] = tuple(Decimal.from_float(x) for x in values)
            except (InvalidOperation, ValueError) as error:
                raise ValueError(f"CSV line {line}: {error}. Expected {','.join(HEADER)}.") from error
    missing = sorted({(r, i) for r in range(1, 7) for i in range(5)} - rows.keys())
    if missing:
        raise ValueError(f"Missing CSV word/component rows: {missing}.")
    return rows


def compare(reference, native):
    maxima = [Decimal(0), Decimal(0)]
    residuals = [Decimal(0), Decimal(0)]
    errors = []
    for (word, i), row in sorted(reference.items()):
        for col, exact in enumerate(row):
            group = int(col > 0)
            observed = native[word, i][col]
            expected = exact.decimal()
            delta = observed - expected
            maxima[group] = max(maxima[group], abs(delta))
            if abs(delta) > TOLERANCE:
                errors.append(f"word {word}, component {i}, {HEADER[col+2]}: "
                              f"native {observed:.15g}, exact {expected:.15g}, difference {delta:+.3e}")
    for i in range(5):
        for col in range(6):
            signed = sum((1 if r % 2 else -1) * native[r, i][col] for r in range(1, 7))
            group = int(col > 0)
            residuals[group] = max(residuals[group], abs(signed))
            if abs(signed) > TOLERANCE:
                errors.append(f"alternating sum for component {i}, {HEADER[col+2]}: {signed:+.3e}")
    def scientific(x):
        return f"{float(x):.6e}"
    print("Published scalar/j pairs: 6/6 exact. Exact alternating field and Jacobian sums: zero.")
    print(f"Maximum absolute error in 30 values: {scientific(maxima[0])}")
    print(f"Maximum absolute error in 150 Jacobian entries: {scientific(maxima[1])}")
    print(f"Maximum absolute alternating field sum: {scientific(residuals[0])}")
    print(f"Maximum absolute alternating Jacobian sum: {scientific(residuals[1])}")
    if errors:
        raise ValueError(f"{len(errors)} comparison(s) exceed {TOLERANCE}:\n" + "\n".join(errors[:8]))
    print(f"All comparisons passed at absolute tolerance {TOLERANCE}.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path, nargs="?",
                        default=Path(__file__).resolve().parent / "results" / "six-word-values-and-jacobians.csv")
    args = parser.parse_args()
    with localcontext() as context:
        # Compare recovered binary64 data to an 80-digit evaluation of each exact pair.
        context.prec = 80
        compare(exact_reference(), read_native(args.csv))


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, csv.Error) as error:
        print(f"Verification failed: {error}", file=sys.stderr)
        sys.exit(1)
