# Transport across a curved nuclear envelope

An off-centre sphere separates the nucleus from the cytoplasm. The shared surface carries an opening fraction that controls exchange between two independently represented concentrations. Geometry and parameters are scaled for numerical testing.

Open [project.pprj](project.pprj), select [curved-nuclear-transport.p](curved-nuclear-transport.p) and choose **Run File**.

## Follow transfer

With permeability $0.08g$, the rate from the cytoplasm into the nucleus is $0.08g(u-v)$. A single interface quadrature supplies both signs. A quadratic gate on the curved interface represents an affine variation with physical position. The script checks equal and opposite rates and tracks total material over the five steps. The initial nuclear concentration is zero.

## Predict the gate

The target $g_\infty=0.5+0.4x$ varies along the envelope. A backward Euler step of duration $\Delta t$ for $g'=8(g_\infty-g)$ gives

$$g_n=g_\infty\left(1-(1+8\Delta t)^{-n}\right).$$

The first figure shows the gate on the internal surface. The second tracks mean concentrations in the two volumes. The comparison with the recurrence tests the discrete time update. Repeat with smaller steps to study the continuous dynamics.

Related project · [Compare full trajectories on successively finer grids](../adaptive-nuclear-transport/README.md)
