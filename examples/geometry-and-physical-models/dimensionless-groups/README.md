# Dimensionless groups from an exact dimension matrix

Call `symadvanced("dimensionless_groups", D)`. Rows of `D` list the
chosen base dimensions and columns list quantities in the given order.
An entry gives the exact rational exponent of that base dimension in the
quantity. The output `value` has one row per quantity and one column per
group. A column (v) specifies the exponents of a dimensionless product
of the quantities. Negative exponents require nonzero quantities when
evaluating the product. The operation returns exponents, so it makes no
choice of physical scales or numerical quantity values.

Each exponent column is scaled to primitive integers with a positive
entry at its free coordinate. The basis spans the rational nullspace.
It need not generate every integer solution using integer combinations.
Studio checks the exact dimension balance (D v = 0) for each column
and returns `dimension_rank`, `groups`, `base_dimensions` and
`quantities`. A full-rank matrix can return zero groups successfully.
Input limits are 1–16 rows and columns and 4096 bits per rational
coefficient component, subject to the host work and cancellation bounds.

For columns ordered as dynamic viscosity, density, speed and length,
the example recovers the group `[-1;1;1;1]`, the Reynolds number.
