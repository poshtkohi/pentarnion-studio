# Elliptic quaternion reference

`elliptic-reference.csv` is a headerless matrix of 241 rows. Its five
columns are physical time and the four Hamilton coefficients
`q0, qi, qj, qk`. Row `j+1` is evaluated at `j*T/240`, including
time zero and the analytic period

```text
T = 0.2753705115657996545442297...
T/240 = 0.001147377131524165227267624...
```

The standalone generator uses 70-decimal-digit arithmetic and Boost.Math
elliptic integrals. Boost accepts the modulus `sqrt(m)`. If `phi` is
the continuously unwrapped Jacobi amplitude, `v = F(phi,k)` and
`epsilon(v|m) = E(phi,k)`. The generator solves the given physical-time
equation on `0 <= phi <= 2*pi`, equivalent to `0 <= v <= 4*K`. It uses
a bracketed Newton step with `dt/dphi = r/(omega*dn)`, obtained from
`dt/dv = r/omega`. It then evaluates the four-component analytic curve.

The generator independently integrates the time derivative using composite
Gauss–Legendre quadrature and checks the analytic state derivative against
the left-coefficient Hamilton cubic vector field. In the Windows run,
the maximum time inversion residual was `1.210e-60`, the independent time
quadrature difference was `3.645e-52`, and the maximum quaternion derivative
residual was `4.064e-75`. The CSV retains 25 significant decimal digits.
Reading it as binary64 incurs a measured maximum time rounding of
`2.554e-17` and a maximum quaternion difference of `1.820e-15` relative
to the analytic curve evaluated at the stored time. These values describe
reference evaluation, separate from Studio's integration error.

The generator requires C++20 and Boost headers. The verified Windows
configuration uses MinGW GCC 16.2.0 and Boost 1.92. From a shell whose
compiler can find those headers, regenerate the CSV with

```powershell
g++ -std=c++20 -O2 generate-elliptic-reference.cpp -o generate-elliptic-reference.exe
.\generate-elliptic-reference.exe elliptic-reference.csv
```

Studio reads the checked-in CSV directly. Regeneration requires no
Studio solver or trajectory data.

[Legendre elliptic integrals in Boost.Math](https://www.boost.org/doc/libs/latest/libs/math/doc/html/math_toolkit/ellint/ellint_2.html)  
[Jacobi amplitude and epsilon identities](https://dlmf.nist.gov/22.16)
