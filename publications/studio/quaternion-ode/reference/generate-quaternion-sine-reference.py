"""Generate the resonant Hamilton quaternion-sine benchmark from quadratures.

Requires Python 3.10+ and NumPy. Run this file to write the adjacent headerless
quaternion-sine-reference.csv, with 241 rows in (t, scalar, i, j, k) order.
The projected oval is computed from the local primitive of 1/P. The optional
direct quaternion integration below is solely an independent cross-check.
"""

from pathlib import Path
import cmath
import math

import numpy as np
from numpy.polynomial.legendre import leggauss
from numpy.polynomial.polynomial import polydiv, polyval


EPSILON = 0.05
TARGET_PHASE = 4 * math.pi / 3
R_GUESS = 1.82660487041381
SAMPLES_PER_MERIDIAN = 80


def bisect_root(function, lower, upper):
    """Locate a simple zero with a sign bracket down to binary64 precision."""
    left = function(lower)
    right = function(upper)
    if left == 0:
        return lower
    if right == 0:
        return upper
    if math.copysign(1, left) == math.copysign(1, right):
        raise ValueError("Root bracket does not contain a sign change")
    for _ in range(60):
        middle = (lower + upper) / 2
        if middle == lower or middle == upper:
            return lower if abs(left) <= abs(right) else upper
        value = function(middle)
        if value == 0:
            return middle
        if math.copysign(1, value) == math.copysign(1, left):
            lower, left = middle, value
        else:
            upper, right = middle, value
    return (lower + upper) / 2


def analytic_p(z):
    return -math.pi + z + z * cmath.sin(z)


def primitive_coefficients(center, degree):
    """Taylor coefficients of F(center+w)-F(center), with F'=1/P."""
    cycle = cmath.sin(center), cmath.cos(center), -cmath.sin(center), -cmath.cos(center)
    sine = [cycle[n % 4] / math.factorial(n) for n in range(degree)]
    p = [-math.pi + center + center * sine[0]]
    p.extend(center * sine[n] + sine[n-1] + (n == 1) for n in range(1, degree))

    reciprocal = [1 / p[0]]
    for n in range(1, degree):
        reciprocal.append(-sum(p[j] * reciprocal[n-j] for j in range(1, n+1)) / p[0])
    return np.array([0j] + [coefficient / (n + 1) for n, coefficient in enumerate(reciprocal)])


class Oval:
    def __init__(self, radius, degree, order):
        self.radius = radius
        x_center = bisect_root(lambda x: analytic_p(complex(x, radius)).real, 1.1, 1.45)
        self.x_plus = x_center + EPSILON
        self.primitive = primitive_coefficients(complex(self.x_plus, radius), degree)
        horizontal = self.primitive.real[1:]
        # F(x_plus+u,R) / u removes the right-hand zero exactly.
        self.left_offset = bisect_root(lambda u: polyval(u, horizontal), -0.18, -0.055)
        self.horizontal_factor, remainder = polydiv(horizontal, [-self.left_offset, 1])
        if max(abs(remainder)) > 2e-14:
            raise ArithmeticError("The lower endpoint does not satisfy the oval level")
        self.nodes, self.weights = leggauss(order)

    @property
    def x_minus(self):
        return self.x_plus + self.left_offset

    def vertical_factor(self, offset, delta):
        """Real vertical divided difference, well defined when delta=0."""
        complex_offset = offset + 1j * delta
        running = self.primitive[-1]
        divided = np.zeros_like(complex_offset)
        for coefficient in self.primitive[-2::-1]:
            divided = divided * complex_offset + running
            running = running * offset + coefficient
        return (1j * divided).real

    def on_upper_oval(self, phi):
        """Return x, Y, beta and G=Y²/[(x_+-x)(x-x_-)]."""
        # Using sin(phi/2)^2 evaluates very short distances from x_+
        # without subtracting nearly identical cosines.
        offset = self.left_offset * np.sin(phi/2)**2
        x = self.x_plus + offset
        length = -self.left_offset
        lever = (length * np.sin(phi) / 2)**2
        horizontal = polyval(offset, self.horizontal_factor)
        # Write r-R = lever * sigma. Factoring the two horizontal zeros
        # solves the level equation uniformly, including both endpoints.
        sigma = horizontal / self.vertical_factor(offset, 0)
        for _ in range(10):
            sigma = horizontal / self.vertical_factor(offset, lever * sigma)
        delta = lever * sigma
        if np.max(np.abs(sigma * self.vertical_factor(offset, delta) - horizontal)) > 2e-14:
            raise ArithmeticError("The vertical level solve failed to converge")
        factor = sigma * (2*self.radius + delta)
        radius = self.radius + delta
        z = x + 1j * radius
        beta = (-math.pi + z + z * np.sin(z)).imag / radius
        if np.any(beta <= 0) or np.any(factor <= 0):
            raise ArithmeticError("Projected oval is not the connected upper branch")
        return x, np.sqrt(lever * factor), beta, factor

    def quadratures(self, phase):
        """Compute U and V by Gauss–Legendre after x=midpoint+a cos(phi)."""
        endpoint = np.asarray(phase)[..., None]
        local_phase = endpoint/2 * (self.nodes + 1)
        _, _, beta, factor = self.on_upper_oval(local_phase)
        regularized = 1 / np.sqrt(factor)
        half_length = endpoint[..., 0] / 2
        time = half_length * np.sum(regularized / beta * self.weights, axis=-1)
        angle = half_length * np.sum(regularized * self.weights, axis=-1)
        return time, angle


def solve_reference(degree, order):
    def phase_defect(radius):
        oval = Oval(radius, degree, order)
        return 2 * oval.quadratures(math.pi)[1] - TARGET_PHASE

    radius = bisect_root(phase_defect, R_GUESS - 0.025, R_GUESS + 0.025)
    oval = Oval(radius, degree, order)
    half_time, half_phase = oval.quadratures(math.pi)
    meridian = 2 * half_time
    angle_per_meridian = 2 * half_phase
    half_samples = SAMPLES_PER_MERIDIAN // 2
    targets = np.linspace(0, half_time, half_samples + 1)

    low = np.zeros(half_samples - 1)
    high = np.full(half_samples - 1, math.pi)
    for _ in range(55):
        midpoint = (low + high) / 2
        midpoint_times, _ = oval.quadratures(midpoint)
        before = midpoint_times < targets[1:-1]
        low = np.where(before, midpoint, low)
        high = np.where(before, high, midpoint)
    phi = np.concatenate(([0.0], (low + high) / 2, [math.pi]))
    x, y, _, _ = oval.on_upper_oval(phi)
    y[[0, -1]] = 0
    _, angles = oval.quadratures(phi)

    i_axis = np.array([1., 1., 1.]) / math.sqrt(3)
    j_axis = np.array([1., -1., 0.]) / math.sqrt(2)
    k_axis = np.cross(i_axis, j_axis)
    steps = 3 * SAMPLES_PER_MERIDIAN
    time = np.linspace(0, 3 * meridian, steps + 1)
    result = np.zeros((steps + 1, 5))
    result[:, 0] = time
    for n in range(steps + 1):
        circuit, local = divmod(n, SAMPLES_PER_MERIDIAN)
        reflected = local > half_samples
        folded = SAMPLES_PER_MERIDIAN - local if reflected else local
        in_plane = -y[folded] if reflected else y[folded]
        angle = angle_per_meridian - angles[folded] if reflected else angles[folded]
        theta = angle + circuit * angle_per_meridian
        result[n, 1] = x[folded]
        result[n, 2:] = in_plane*i_axis + radius*(math.cos(theta)*j_axis + math.sin(theta)*k_axis)

    returns = result[::SAMPLES_PER_MERIDIAN, 2:]
    measured = np.column_stack((returns @ j_axis, returns @ k_axis)) / radius
    target = np.array([[1, 0], [-.5, -math.sqrt(3)/2], [-.5, math.sqrt(3)/2], [1, 0]])
    return_error = float(np.max(np.abs(measured-target)))
    if return_error > 8e-14:
        raise ArithmeticError("Resonant meridian returns disagree with the stated Hamilton projections")
    return result, (radius, oval.x_plus, meridian, oval.x_minus, return_error, angle_per_meridian)


def quaternion_product(a, b):
    s, x, y, z = a
    t, u, v, w = b
    return (
        s*t - x*u - y*v - z*w,
        s*u + t*x + y*w - z*v,
        s*v + t*y + z*u - x*w,
        s*w + t*z + x*v - y*u,
    )


def direct_rhs(q):
    scalar, *imaginary = q
    magnitude = math.hypot(*imaginary)
    real_sine = math.sin(scalar) * math.cosh(magnitude)
    sin_scale = math.cos(scalar) * math.sinh(magnitude) / magnitude if magnitude else math.cos(scalar)
    sine_q = real_sine, *(sin_scale*coefficient for coefficient in imaginary)
    product = quaternion_product(sine_q, q)
    summed = (scalar-math.pi+product[0], *(q[j]+product[j] for j in range(1, 4)))
    axis = 1 / math.sqrt(3)
    return quaternion_product((0, axis, axis, axis), summed)


def direct_integrate(reference, relative, absolute):
    """Independent Dormand–Prince 5(4) integration of the Hamilton RHS."""
    weights = (
        (1/5,),
        (3/40, 9/40),
        (44/45, -56/15, 32/9),
        (19372/6561, -25360/2187, 64448/6561, -212/729),
        (9017/3168, -355/33, 46732/5247, 49/176, -5103/18656),
        (35/384, 0, 500/1113, 125/192, -2187/6784, 11/84),
    )
    low_order = (5179/57600, 0, 7571/16695, 393/640, -92097/339200, 187/2100, 1/40)
    differences = tuple(a-b for a, b in zip((*weights[-1], 0), low_order))
    value = tuple(reference[0, 1:])
    time = 0.0
    step = 0.001
    max_error = 0.0
    for row in reference[1:]:
        target = row[0]
        while time < target:
            step = min(step, target-time)
            derivatives = [direct_rhs(value)]
            for weights_row in weights:
                proposed = tuple(value[k]+step*sum(c*d[k] for c, d in zip(weights_row, derivatives)) for k in range(4))
                derivatives.append(direct_rhs(proposed))
            residual = tuple(step*sum(c*d[k] for c, d in zip(differences, derivatives)) for k in range(4))
            scaled = max(abs(err)/(absolute+relative*max(abs(a), abs(b))) for err, a, b in zip(residual, value, proposed))
            if scaled <= 1:
                time += step
                value = proposed
            step *= min(4.0, max(.2, .9*scaled**(-.2))) if scaled else 4.0
            if step < 1e-15 and target-time > 1e-14:
                raise ArithmeticError("Independent Hamilton integration step underflow")
        max_error = max(max_error, math.dist(value, row[1:]))
    return max_error


def main():
    coarse, coarse_constants = solve_reference(degree=20, order=48)
    fine, constants = solve_reference(degree=32, order=80)
    radius, x_plus, meridian, x_minus, returns, phase = constants
    max_refinement_gap = float(np.max(np.linalg.norm(fine[:, 1:]-coarse[:, 1:], axis=1)))
    max_time_refinement = float(np.max(np.abs(fine[:, 0]-coarse[:, 0])))
    max_constant_refinement = max(abs(a-b) for a,b in zip(constants[:4], coarse_constants[:4]))
    direct_coarse = direct_integrate(fine, relative=2e-11, absolute=2e-13)
    direct_fine = direct_integrate(fine, relative=2e-14, absolute=2e-16)
    if max_refinement_gap > 2e-12 or max_time_refinement > 2e-12 or direct_fine > 3e-11:
        raise ArithmeticError("The quadrature refinement or Hamilton cross-check exceeded its threshold")
    path = Path(__file__).resolve().with_name("quaternion-sine-reference.csv")
    np.savetxt(path, fine, delimiter=",", fmt="%.17g")
    print(f"R={radius:.17g}; x0={x_plus:.17g}; x_minus={x_minus:.17g}")
    print(f"Tm={meridian:.17g}; T={3*meridian:.17g}; meridian phase={phase:.17g}")
    print(f"max return-coordinate error={returns:.3g}")
    print(f"quadrature refinement: max state={max_refinement_gap:.3g}; max time={max_time_refinement:.3g}; constants={max_constant_refinement:.3g}")
    print(f"independent Hamilton solve errors (coarse, fine)={direct_coarse:.3g}, {direct_fine:.3g}")
    print(f"wrote {path.name}: {len(fine)} uniformly spaced rows, columns t,q0,qi,qj,qk")


if __name__ == "__main__":
    main()
