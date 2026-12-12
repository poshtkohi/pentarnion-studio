# Generated subalgebras and ideals

Run the program with `penta-run` or choose Run All in the worksheet.

Use `symstructure(operation, A, seeds)` for a rational table in dimensions 1–8.
Each of the 1–16 columns of an exact rational `seeds` matrix contains the
coordinates of one generator in the original basis. The returned
`value` contains an exact basis for the smallest qualifying subspace.

- `generated_subalgebra` closes the seed span under its own ordered products.
  The ambient unit belongs to the subalgebra only if the generators produce it.
- `generated_left_ideal` closes under left multiplication by the ambient algebra.
- `generated_right_ideal` closes under right multiplication by the ambient algebra.
- `generated_two_sided_ideal` closes under both ambient actions.

The certificate checks every original seed, every required product of basis
vectors, and the construction of each independent result vector from the
seeds and earlier products. The structured `data` field contains the
generation witness with zero-based indices. A zero space has its original
ambient row count and zero columns. No associativity assumption is used.
