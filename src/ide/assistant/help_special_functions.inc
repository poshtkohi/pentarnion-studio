 {"PENTA-special-functions","Special Functions","Toolboxes · Special Functions",QStringLiteral(R"HELP(
Evaluate standard mathematical functions directly in numerical programs. A call returns a numerical value of the appropriate type or a checked diagnostic. Several routines also lift a real-coefficient analytic function to an algebra element without changing its multiplication table.

## Choose a topic

| Topic | What it covers |
| --- | --- |
| [Scalar Special Functions](penta-help://topic/PENTA-special-functions-scalar) | Gamma and beta functions, Bessel and Airy functions, elliptic functions, orthogonal polynomials and more. |
| [Algebra-Valued Special Functions](penta-help://topic/PENTA-special-functions-algebra) | Complex slices, imported tables, nilpotent directions and algebraic functional calculus. |
| [Certified Evaluation and Series](penta-help://topic/PENTA-special-functions-certified) | Exact hypergeometric series and rigorous complex rectangular enclosures. |

## A first calculation

```p
real f = gamma(5);
assert(abs(f-24)<1e-12);
real J = besselj(0,0);
assert(abs(J-1)<1e-12);
display(f,J);
```

The numerical calls use ordinary binary64 arithmetic. Real and complex values use the documented function domains. General algebra-valued calls have additional checks described in the algebra topic. The optional FLINT provider enables additional complex function evaluations and the arbitrary-precision enclosure workflow. A numerical value alone is not an interval certificate.

Parameters are real scalars and normally precede the value, for example besselj(nu,x). The existing Jacobi functions retain jacobisn(u,m), jacobicn(u,m) and jacobidn(u,m).

Native functions support ordinary value evaluation. Analytic first argument derivatives are available for the supported canonical numeric types with shape parameters fixed. Native parameter derivatives, generic algebra AD, higher automatic derivatives and standalone native ODE-body calls are diagnosed when unsupported. Open [Native special-function derivatives](examples/special-functions/scalar-and-complex/native-derivatives.p) to compare a scalar Gamma derivative and a transverse Pentarnion Jacobian column.

Examples are grouped in examples/special-functions. For parameter conventions and branch restrictions read [the guide](docs/special-functions.md).
)HELP")},
 {"PENTA-special-functions-scalar","Scalar Special Functions","Toolboxes · Special Functions · Numerical values",QStringLiteral(R"HELP(
The argument of a numerical special function may be a real or complex scalar, or a supported numeric array. Array calls operate on each entry. Other parameters are ordinary real scalars. Availability of complex evaluations depends on the function and installed provider.

| Family | Calls |
| --- | --- |
| Gamma and beta | gamma(x), rgamma(x), loggamma(x), digamma(x), beta(a,x), gammainc(a,x), gammaincc(a,x), betainc(a,b,x) |
| Zeta | zeta(x), hurwitzzeta(a,x) |
| Error and Fresnel | erf(x), erfc(x), erfi(x), erfcx(x), fresnels(x), fresnelc(x) |
| Scaled trigonometric | sinpi(x), cospi(x), sincpi(x) |
| Airy and Bessel | airyai(x), airybi(x), besselj(nu,x), bessely(nu,x), besseli(nu,x), besselk(nu,x) |
| Hypergeometric | hypergeometric0f1(b,x), hypergeometric1f1(a,b,x), hypergeometric2f1(a,b,c,x), tricomi(a,b,x), dilog(x) |
| Elliptic | ellipk(m), ellipe(m), ellipf(m,phi), ellipeinc(m,phi), jacobisn(u,m), jacobicn(u,m), jacobidn(u,m) |
| Orthogonal polynomials | legendre(n,x), chebyshevt(n,x), chebyshevu(n,x), hermite(n,x), laguerre(n,x) |

The incomplete gamma calls return the normalized lower and upper functions P and Q. For real arguments, use a>0 and x>=0. The incomplete beta call returns the normalized lower function I; use positive real shapes and 0<=x<=1. The first argument of beta(a,x) is a positive real shape.

Elliptic integrals use the parameter m and Jacobi functions use real 0<=m<=1. For incomplete elliptic integrals, the angle phi is in radians. Orthogonal polynomial degrees are integers from 0 through 10000. Hermite uses the physicists' convention and Laguerre uses the ordinary, unassociated polynomial.

```p
real x=1;
assert(abs(gammainc(2,x)+gammaincc(2,x)-1)<1e-12);
assert(abs(legendre(2,0.5)+0.125)<1e-12);
assert(abs(ellipk(0)-acos(-1)/2)<1e-12);
```

Singularities, nonrepresentable outputs and unsupported real or complex branch values raise diagnostics. Complex functions use the documented principal continuation. For an exact input rectangle or a certified error bound, use [Certified Evaluation and Series](penta-help://topic/PENTA-special-functions-certified).

Open [Real and Complex Special Functions](examples/special-functions/scalar-and-complex/real-and-complex.p) or [Elliptic Functions and Orthogonal Polynomials](examples/special-functions/scalar-and-complex/elliptic-and-polynomial.p).
)HELP")},
 {"PENTA-special-functions-algebra","Algebra-Valued Special Functions","Toolboxes · Special Functions · Functional calculus",QStringLiteral(R"HELP(
A real-coefficient analytic function can act directly on an algebra value. The input's coefficients retain their declared basis, unit and multiplication law.

For an element p=a+v with pure direction v and positive r satisfying \(v^2=-r^2\), use the associated complex slice

\[
f(p)=\operatorname{Re}f(a+ir)+\frac{v}{r}\operatorname{Im}f(a+ir).
\]

A scalar p uses its real value. A complex function requiring a nonreal result at an exactly real algebra argument has no supplied imaginary direction.

The common slice construction applies to Pentarnions, quaternions, octonions and sedenions. Split or nilpotent monogenic subalgebras use their own scalar or derivative functional calculus. For a dual quaternion q+eps*h, the central nilpotent eps gives f(q)+eps*Df(q)[h], including perturbations h transverse to q's slice. For a user-defined table, Studio requires a proved unit and power-associative structure. Scalar parameters remain real in every case.

```p
use_algebra("A_gamma", gamma=1);
pentarnion q=2+0.25*i;
assert(norm2(gamma(q+1)-q*gamma(q))<1e-20);
display(gamma(q));
```

The Gamma recurrence here is an identity within the same one-element associative subalgebra. A general algebra value may have more than two generated coordinates. The supported nonpolynomial spectral calculation must be well conditioned, with the function defined at its scalar spectral values. Orthogonal polynomials instead use a finite recurrence in the one-element algebra and therefore also handle defective monogenic algebras within the work limit. Other defective nonquadratic cases produce a diagnostic.

A generic table without proved power associativity is rejected for whole-element special functions. Products of different elements remain explicitly ordered; user-written ordered expressions are available when a different mathematical bracketing is intended. Special-function shape parameters remain scalar real values.

Open [Built-in algebra slices](examples/special-functions/algebra-valued/slices.p) and [Imported algebra functional calculus](examples/special-functions/algebra-valued/imported-algebras.p).
)HELP")},
 {"PENTA-special-functions-certified","Certified Evaluation and Series","Toolboxes · Special Functions · Symbolic evidence",QStringLiteral(R"HELP(
Use the optional FLINT provider for rigorous complex rectangles and derivative enclosures through the existing symadvanced workflow. In an exact two-row argument matrix, the first row gives the real lower and upper endpoints, and the second gives the imaginary lower and upper endpoints. Parameters have one four-column row per parameter.

```p
symbolic_matrix Z=symexactmatrix("[5,5;0,0]");
record bounds=symadvanced("special_function_enclosure",Z,
    options(function="gamma",bits=192));
assert(bounds.outcome=="enclosed");
display(bounds.text);
```

Check outcome and evidence before using the endpoints. Supported functions include Gamma, zeta, error and Fresnel functions, Airy and Bessel functions, hypergeometric functions and dilogarithm. Select bits from 32 through 2048, and supported pure or mixed derivatives through total order eight. The certified function names differ from some direct calls, for example bessel_j and hypergeometric_2f1. Principal branch cuts and singularities still restrict the input rectangles. Failed certification reports a diagnostic.

Use symadvanced("gauss_series",a,b,c,options(order=N)) and symadvanced("hypergeometric_series",upper,lower,options(order=N)) for exact rational formal coefficients with supported parameter and resonance conditions. This evidence has a different meaning from numerical continuation or a floating result.

Open [Certified special-function enclosures](examples/special-functions/certified-evaluation/special-function-enclosures.p). Reference [complex special-function enclosures](docs/release-c-special-functions-transport.md) and [mixed special-function derivatives](docs/mixed-special-functions-and-newton-branches.md) for the certified families and restrictions.
)HELP")},
