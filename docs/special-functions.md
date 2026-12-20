# Special Functions

The Special Functions toolbox provides direct binary64 numerical calls for standard
functions and a separate certified complex-evaluation workflow. Numerical
arguments can be real, complex or supported algebra elements. Array calls apply
the function to each element using the same scalar parameters. A returned
floating-point result is an approximation.

The optional FLINT provider enables additional complex-valued functions and
higher-precision certified evaluation. Depending on the function and input,
a provider may be required. An unavailable provider is reported as a diagnostic.
The ordinary binary64 calls do not produce certified error intervals.

## Numerical calls

All parameters other than the value are real scalars. The value is normally the
last argument, with the existing Jacobi calls retaining their argument-first
syntax.

| Family | Function signatures |
| --- | --- |
| Gamma | gamma(x), rgamma(x), loggamma(x), digamma(x) |
| Beta and incomplete gamma | beta(a,x), gammainc(a,x), gammaincc(a,x), betainc(a,b,x) |
| Zeta | zeta(x), hurwitzzeta(a,x) |
| Error functions | erf(x), erfc(x), erfi(x), erfcx(x) |
| Fresnel functions | fresnels(x), fresnelc(x) |
| Trigonometric functions scaled by pi | sinpi(x), cospi(x), sincpi(x) |
| Airy | airyai(x), airybi(x) |
| Bessel | besselj(nu,x), bessely(nu,x), besseli(nu,x), besselk(nu,x) |
| Hypergeometric | hypergeometric0f1(b,x), hypergeometric1f1(a,b,x), hypergeometric2f1(a,b,c,x) |
| Tricomi and dilogarithm | tricomi(a,b,x), dilog(x) |
| Complete elliptic integrals | ellipk(m), ellipe(m) |
| Incomplete elliptic integrals | ellipf(m,phi), ellipeinc(m,phi) |
| Jacobi elliptic functions | jacobisn(u,m), jacobicn(u,m), jacobidn(u,m) |
| Orthogonal polynomials | legendre(n,x), chebyshevt(n,x), chebyshevu(n,x), hermite(n,x), laguerre(n,x) |

### Parameter conventions

- The incomplete gamma functions gammainc and gammaincc return the normalized
  lower and upper functions P(a,x) and Q(a,x). Set real shape a>0. Real x is
  nonnegative and P+Q=1 wherever both are defined.
- betainc(a,b,x) is the normalized lower incomplete beta I_x(a,b). Shapes
  a and b are positive and real. A real argument x lies in [0,1].
- beta(a,x) takes a positive real first shape. For ordinary real beta, the
  second shape is positive.
- hurwitzzeta(a,x) represents the Hurwitz zeta zeta(x,a) with positive real
  shift a.
- ellipk and ellipe take parameter m (modulus squared). The complete first-kind
  integral is singular at m=1. Incomplete ellipf and ellipeinc take real m in
  [0,1] and amplitude phi in radians. The Jacobi functions also use real
  parameter m in [0,1] and keep their original signature.
- Orthogonal polynomial degree n is an integer from 0 through 10000. Hermite
  uses the physicists' polynomial convention. Laguerre uses the ordinary
  unassociated family.
- fresnels and fresnelc integrate sin(pi*t*t/2) and cos(pi*t*t/2), respectively.
  sincpi has removable value 1 at zero.

### Domains and diagnostics

Real calls reject inputs for which the supported function does not have a
representable real value. Complex calls use the documented principal branches
and may require FLINT. In particular, the principal log-Gamma, Tricomi U and
branch-sensitive Bessel functions have a nonpositive-real cut. Fixed integer-order
Bessel J and I are entire in their argument. Gauss 2F1 is branch-sensitive on
[1,+infinity). The dilogarithm has a cut beyond 1. Incomplete gamma and beta
routines also have domain and branch restrictions. These are numerical API
guards, so the engine can reject cases even where a separate mathematical
analytic continuation would exist.

A nonfinite input, a parameter outside its supported class, a pole, an ambiguous
branch evaluation, an unavailable provider and a nonrepresentable answer
produce diagnostics. Ordinary compiled native functions use the same value
bridge for scalar and supported algebra inputs. The first argument derivatives
are analytic for real, complex and canonical built-in algebra values, with
special-function parameters held fixed. Parameter derivatives, generic
algebra AD, second and third automatic derivatives and standalone native ODE
body evaluation are not covered by this direct-call bridge. The separate
certified enclosure API supports its documented parameter and mixed derivatives.
Symbolic series and rigorous argument enclosures have separate contracts.

## First examples

```p
real p = gamma(5);
assert(abs(p-24)<1e-12);
real j = besselj(0,0);
assert(abs(j-1)<1e-12);
display(p,j);
```

For a positive real argument, the identity P+Q=1 compares the two incomplete
gamma functions.

```p
assert(abs(gammainc(2,1)+gammaincc(2,1)-1)<1e-12);
```

## Native value and Jacobian example

Ordinary native functions can evaluate Gamma and return its binary64 value.
A first analytic argument derivative is also available through the native
Jacobian operation, with function parameters held fixed.

```p
native function real gamma_scalar(real x) {
    return gamma(x);
}
matrix J=jacobian(gamma_scalar,3.0);
assert(abs(J(1,1)-2*digamma(3))<1e-10);
```

The full example also checks a transverse Pentarnion derivative in a basis
direction other than the one defining the original argument slice. See
[Native special-function derivatives](../examples/special-functions/scalar-and-complex/native-derivatives.p).

## Algebra-valued special functions

For built-in Pentarnions, quaternions, octonions and sedenions the pure direction
of a value generates a complex slice. Suppose p=a+v and v*v=-r*r with real
r>0. On a conjugation-compatible branch, the associated function is

\[
f(p)=\operatorname{Re} f(a+ir) + (v/r)\operatorname{Im} f(a+ir).
\]

The unit, basis, algebra context and direction are preserved. Exactly real
algebra values use the real scalar result. A nonreal result at an exactly real
input has no selected imaginary direction, so the engine diagnoses that case.
The formula requires scalar parameters and a scalar function defined on the
particular complex domain.

A split slice with v*v=r*r uses the two real spectral arguments a+r and a-r.
A nilpotent direction v with v*v=0 uses f(a)+f'(a)*v where the derivative is
available. The derivative is the scalar analytic derivative.

Dual quaternions extend this calculus to a quaternion q with an arbitrary
quaternion perturbation h. If the central dual unit eps has eps*eps=0, the
analytic functional calculus is f(q+eps*h)=f(q)+eps*Df(q)[h]. Df(q)[h] is the
full real Fréchet directional derivative, including h outside the complex slice
generated by q.

More general exact unital power-associative tables are supported over the
monogenic subalgebra, which is the associative subalgebra generated by the
single supplied value and the unit. Studio checks the relevant structure.
For nonpolynomial functions the nonquadratic calculation uses a guarded
spectral method, and can reject defective, ill-conditioned or otherwise
unsupported cases. Undefined values of the scalar function at the computed
spectral arguments also prevent evaluation. The five ordinary orthogonal
polynomial families instead use finite recurrences inside the one-element
subalgebra. They also admit defective monogenic elements when the bounded
degree and multiplication workload checks succeed. Arbitrary multi-element products are not part of this
one-element calculus. Their original order and parenthesization remain in force.

The imported multiplication table is not replaced with an implicit
quaternion or real matrix model. A user-defined unit may be a linear
combination of basis elements. For example, an exact table for three
coordinatewise real factors has three orthogonal idempotents e1, e2 and e3,
with unit e1+e2+e3. Gamma on the value 2*e1+3*e2+4*e3 gives
e1+2*e2+6*e3.

Generic tables without proved power associativity are diagnosed by the direct
whole-element functions. Explicitly ordered user-written expressions allow a
different definition with chosen parenthesization. Algebra-valued shape
parameters are outside the scalar-parameter API because general noncommuting
parameters need a separately defined ordering.

## Certified complex values and symbolic series

The existing optional FLINT operation
symadvanced("special_function_enclosure",Z,options(...)) returns rigorous
rectangular enclosures when supported. The first row of exact argument matrix
Z is its real interval and the second row its imaginary interval. Place each
parameter rectangle in a four-column row. Available precision is 32 through
2048 bits. Use supported pure or mixed partial derivatives through total
order eight and check the returned outcome before using the value.

```p
symbolic_matrix Z=symexactmatrix("[5,5;0,0]");
record enclosure=symadvanced("special_function_enclosure",Z,
    options(function="gamma",bits=192));
assert(enclosure.outcome=="enclosed");
assert(symtruth(sympredicate("le",enclosure.value(1,1)-24))=="true");
assert(symtruth(sympredicate("ge",enclosure.value(1,2)-24))=="true");
display(enclosure.text);
```

Certified function names include bessel_j and hypergeometric_2f1, unlike the
direct numerical names besselj and hypergeometric2f1. See the
[certified enclosure contract](release-c-special-functions-transport.md) and
[mixed derivative contract](mixed-special-functions-and-newton-branches.md).
These contracts also document pole and cut checks and how an inconclusive
result is reported.

For formal exact evidence, use the existing symadvanced operations gauss_series
and hypergeometric_series to construct normalized rational hypergeometric
series. Formal recurrence checks and finite Taylor coefficients are distinct
from enclosed complex evaluation.

## Example projects

Open the project.pprj in one of these directories under examples/special-functions:

- [Real and complex calculations](../examples/special-functions/scalar-and-complex)
- [Algebra-valued functions](../examples/special-functions/algebra-valued)
- [Certified evaluation](../examples/special-functions/certified-evaluation)

The examples contain numerical identity checks and, where applicable, tests
of branch-aware functional calculus. They can also be launched with the
penta-run command using the project directory as working directory, while
the FLINT-dependent examples require an enabled provider.
