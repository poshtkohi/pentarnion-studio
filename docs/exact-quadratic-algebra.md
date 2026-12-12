# Importing exact quadratic-field algebras

Open the [example project](../examples/algebra-and-identities/exact-quadratic-algebra/project.pprj)
and run `exact-quadratic-algebra.p`. Studio resolves the two JSON tables
relative to the script. The example uses the production `import_algebra`
command and runs on a CPU.

In the version 1 table format, set `coefficient_domain` to `"quadratic"`
and set `field` to `{"radicand":2,"embedding":"positive_real"}`. A coefficient
`["a","b"]` is the exact number `a+b*sqrt(2)`, where both parts are integers
or rational strings. A rational coefficient can use the existing scalar
spelling. The field forces the positive real embedding in ordinary
numerical calculations. Existing rational and floating tables keep their
current formats.

`symexact` keeps ordered basis products in this field. Parenthesize each
multiplication explicitly where the algebra is nonassociative. `symtext`
shows exact results and `symzero` tests exact equality by subtraction.
Ordinary algebra elements and the native solver use the stored binary64
embedding. The canonical table and its stable identity preserve the exact
coefficients, so rounded coordinates cannot merge distinct exact claims.

`algebra_check_gamma1(Aster)` compares all 25 ordered basis pairs to the
built-in exact gamma=1 reference. It reports the differing basis pairs and
coordinates. The bundled README gives a one-coefficient edit to try.

The numerical section compares the imported table with the built-in law
and with a second table obtained by the explicit shear `y=T*x`.
Both tables contain the same field and coefficients in their respective
coordinates. The solver tests the field, analytic Jacobian and sampled
trajectory under the transformation. See the README for the matrix change,
BDF settings and separate numerical tolerances.

```powershell
& "build/windows-release/bin/penta-run.exe" "examples/algebra-and-identities/exact-quadratic-algebra/exact-quadratic-algebra.p"
ctest --test-dir build/windows-release -R '^exact_quadratic_algebra_example$' --output-on-failure
```


## Observed Windows results

The example matched all 25 ordered basis pairs and the exact associator
was i+(k-ell)/2. The zero test disproved a zero associator. Editing the
single i*j coefficient changed exactly one ordered basis pair, including
for an edit too small to change its binary64 approximation.

| Binary64 comparison | Field | Jacobian | Trajectory |
|---|---:|---:|---:|
| Imported and built-in | 1.43e-17 | 7.37e-17 | 4.49e-16 |
| Sheared coordinates and transformed built-in | 1.39e-17 | 1.05e-16 | 4.25e-10 |

The CPU fixture used a staged Windows runner with ML and Lean absent.
