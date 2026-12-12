# Exact local planar Hopf certification

```text
syms x y mu real;
record result=sympoly("certify_planar_hopf",
    [mu*x-y-(x^2+y^2)*x;x+mu*y-(x^2+y^2)*y],[x;y],
    options(parameter=mu,point=symexactmatrix("[0;0]"),parameter_value=0));
```

The field must be an unconditional real rational polynomial in the two
state coordinates and the parameter. Supply a rational point and parameter
value. Studio checks the equilibrium and the Jacobian conditions for
eigenvalues `±iω`, with `ω² > 0`. It solves the differentiated equilibrium
equations to use the derivative of the trace along the moving equilibrium
branch. It computes a cubic radial coefficient in a real linear
normalization, using exact rational operations even for irrational `ω`.

The `value` row gives `ω²`, the crossing speed of the real part of the
eigenvalue and the radial cubic coefficient in that normalization. A
nonzero crossing and a nonzero cubic coefficient give `hopf_certified=1`.
Read `criticality`, `cycle_stability` and `cycle_parameter_direction` for
the classification. A vanishing crossing or cubic term leaves the
nondegenerate classification unresolved. An incorrect equilibrium or
spectrum fails the test. The result concerns the local bifurcation near
the candidate. Finite-amplitude continuation and global periodic orbit
counts require separate proofs.

[Program and worksheet](../examples/dynamics-and-bifurcations/local-planar-hopf) ·
[Archive and replay example](../examples/research-tools-and-studio/hopf-proof-archive) ·
[Hopf bifurcation reference by Yuri Kuznetsov](https://www.scholarpedia.org/article/Andronov-Hopf)
