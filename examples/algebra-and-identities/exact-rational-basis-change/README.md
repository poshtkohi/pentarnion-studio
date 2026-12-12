# Exact rational basis change

Run the program with `penta-run` or choose Run All in the worksheet.

Use `symstructure("basis_change", A, T)` with a rational table A in dimensions
1 through 8. Pass T as an exact rational symbolic matrix. Its columns are
the proposed basis vectors in the original coordinate system.

The result's `value` is an exact n²-by-n symbolic matrix. The one-based row
for a product with left index i and right index j is `(i-1)*n+j`. Row entries
are the product's coordinates in the new basis. The order of each pair is
preserved. The solver verifies both inverse identities and reconstructs
all n² products in the original coordinates before returning a certificate.

The structured `data` field records the supplied basis matrix and its
inverse in row-major order. Where the source definition includes them,
it also records the transformed unit, conjugation and metric. These use
T⁻¹u, T⁻¹CT and TᵀGT, respectively. The certificate concerns the given basis
change. Singular proposals return `failed_verification` with `has_value=0`.
Symbolic parameters, approximate coefficients and radical-field entries
are outside the supported domain.
