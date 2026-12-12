# Exact matrix certificates over prime fields

Run either the program or its worksheet. `symadvanced("modular_matrix", A,
options(prime=7))` returns verified reduced row echelon form (R), rank,
right nullspace, row transform (E) and its inverse. The operation verifies
(EA=R), (EE^{-1}=I), and the right kernel in the declared field.
The nullspace basis is stored as columns.

Use a prime integer from 2 to 2147483647 and an unconditional exact integer
matrix of 1–16 rows and columns. Exact coefficients may have up to 4096 bits.
Composite moduli return an unsupported result. Outputs are reusable
symbolic integer matrices of least nonnegative representatives. Apply the
modular operation to each new integer expression when checking further
congruences. Ordinary symbolic arithmetic retains its usual meaning.
