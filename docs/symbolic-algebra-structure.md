# Exact algebra structure and directional derivatives

Open `project.pprj` and run the script or worksheet. The examples compute
quaternion and cross-product derivations, check a quaternion automorphism,
compare the centre and commutant of a Jordan algebra, and evaluate a
Pentarnion Fréchet derivative at a specified point and direction.

## Structure operations

Call `symstructure("derivations", H)` with an immutable algebra definition.
For a rational multiplication table the engine sets up the derivation equations
on all ordered pairs of basis vectors and solves the homogeneous linear system
over the rationals. It directly verifies the Leibniz equation for every returned
basis map. Each column of `result.value` is one basis vector. For derivations,
a column stores the matrix entries in row-major order, with output coordinates
as rows and input coordinates as columns. The report preserves the ambient
dimension, rank and nullity even when the result has zero columns.

The `commutant` contains all elements that commute with every other element.
The `centre` intersects the commutant with `left_nucleus`,
`middle_nucleus`, and `right_nucleus`. Each nucleus places the unknown
element in the indicated argument of the associator. The `left_annihilator`
solves `x*a=0` for all `a` and the `right_annihilator` solves `a*x=0`.

Pass an exact element of the same algebra as the third argument to
`centralizer`, `left_kernel`, or `right_kernel`. These compute the
solutions of `x*p=p*x`, `p*x=0`, or `x*p=0` for that specific point.
Derivations support up to 16 coordinates. The other linear structure
operations accept up to 64 coordinates subject to work and output limits.

`idempotent_equations` and `square_zero_equations` return the components
of `p*p-p` and `p*p`. `singular_left_equation` and
`singular_right_equation` return the determinant of the indicated
multiplication map. These are defining expressions to set equal to zero.
The report leaves solution sets unresolved.

`automorphism_equations` returns multiplicativity residuals and the
nonzero determinant condition for an exact matrix. Each row corresponds to
one ordered basis pair and each column to an output coordinate.
`verify_automorphism` checks one matrix of rational constants and reports
invertibility and multiplicativity independently. Determinants in these
operations have order at most six.

Approximate and nonrational multiplication tables cannot produce a rational
structure certificate. The active legacy Pentarnion algebra, whose structure
constants include radicals, can still be used for the component derivatives below.

## Exact isomorphism certificates

Use `symstructure("verify_isomorphism", A, B, T)` with two exact rational
multiplication tables of dimension at most eight. Columns of the exact
symbolic matrix `T` give each source basis vector in target coordinates.
The checker verifies both inverse identities and each ordered equation
`T(e_i*e_j)=(T e_i)*(T e_j)`. It also checks declared unit coordinates and
their transport. The report records the two source identities,
a typed inverse, and the exact determinant.

For a failed multiplicativity check, `witness` contains the nonzero
residual in target coordinates. The first failed basis pair uses one-based
indices. A singular candidate and different algebra dimensions are
reported separately. The supported operation verifies a supplied map.
Searching for a map is a separate problem.

The [shifted dual-number example](../examples/algebra-and-identities/verify-dual-algebra-isomorphism)
certifies a map between a builtin algebra and an imported rational table,
and shows an invertible candidate that fails on a basis product.

## Directional derivatives

`symfrechet(expression, ordered_variables, direction)` applies a first
derivative to one supplied direction. The optional fourth argument applies the
second derivative to two fixed directions. Coordinates can be scalar symbols
or ordered component lists. Both directions are held fixed in differentiation.
A fifth argument to `symfrechet` contracts the exact third derivative with
three fixed directions. Use `symfrechet(F,X,options(order=k))` for the exact
coordinate differential with order 1, 2 or 3. The returned symbolic matrix
flattens the original output components in row-major order into rows. The
columns index the differentiated coordinates in the supplied order, with
the last index varying fastest. For coordinates [x;y], the second
differential uses columns (x,x), (x,y), (y,x), (y,y). Higher exact operations
retain source conditions and accept at most 4096 coordinate partials.
See [the differentiated octonion associator](../examples/algebra-and-identities/octonion-associator-differential).

Use `symjacobian` to obtain the matrix of the first derivative. Algebra-valued
expressions retain their type and are differentiated after expanding the exact
components of the originally bracketed products.

The implementation uses the scalar core's differentiation rules. For complex
results those rules cover supported holomorphic operations on their admitted
domains. A general real-linear derivative of a complex expression involving
conjugation requires a separate real-coordinate representation.

## Variational equations

`symeulerlagrange(L, coordinates, velocities, accelerations[, time])` returns
the coordinate residuals d/dt(∂L/∂v) − ∂L/∂q for a first-order scalar
Lagrangian. Coordinate, velocity and acceleration symbols must be distinct
and ordered consistently. The optional time symbol includes explicit time
dependence. For an algebra-product action, select the required scalar
functional first. The example uses the scalar coordinate of quaternion
products and verifies both resulting oscillator equations.

## Exterior derivative and wedge

`symform("exterior", coefficients, coordinates, options(degree=k))`
computes the exterior derivative. Pass the coefficients in the
lexicographic order of increasing coordinate-index tuples. In three
coordinates x, y, z the coefficient order for a two-form is
dx∧dy, dx∧dz, dy∧dz.

Use `symform("wedge", coefficients, coordinates, options(degree=k,
other_degree=l, other=second_coefficients))` for exterior multiplication.
These operations require distinct coordinate symbols and work in at most
eight coordinates. They do not require a metric.
