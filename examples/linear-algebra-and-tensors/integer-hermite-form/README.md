# Integer row Hermite form

Open the project and run either example. The integer row lattice has
Hermite basis rows `[2,8]` and `[0,10]`, followed by a zero row. The
example checks that a different generating set yields the same basis
and that the reported row transform reconstructs the form exactly.

`symadvanced("hermite_form", A)` returns the form in `value`, the
unimodular row transformation in `transform`, and the exact `rank`
and `transform_determinant`. The response data also lists the one-based
pivot columns. The input admits 1–16 rows and columns with unconditional
exact integer coefficients of at most 1024 bits. Intermediate coefficients
in the form and transform are capped at 4096 bits. The independent
fraction-free determinant check has a 16384-bit intermediate bound.
The operation depends on the native symbolic workflow module.

The row convention uses positive pivots and reduces each entry above a
pivot to the half-open interval from zero to that pivot. [Row Hermite convention](https://flintlib.org/doc/fmpz_mat/index.html#hermite-normal-form)
