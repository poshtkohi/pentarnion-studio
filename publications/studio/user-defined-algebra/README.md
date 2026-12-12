# Solving equations in a user-defined algebra

Import a three-dimensional rational multiplication table into Pentarnion Studio and solve two equations with the same multiplier and target. The side on which the multiplier acts determines whether the equation has a solution.

## Run the example

1. Keep the [multiplication table](ordered-product-table.json) beside the project file.
2. Open [user-defined-algebra.pprj](user-defined-algebra.pprj) in [Pentarnion Studio v1.0.0](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
3. Open [ordered-equations.p](ordered-equations.p) and choose **Run File**. The Command Window prints the solution family and the inconsistency certificate.

## Multiplication table

The ordered basis is $(1,u,v)$, with $1$ the two-sided identity. Among products of $u$ and $v$, only $uv=v$ is nonzero. In particular, $(uu)v=0$ while $u(uv)=v$, so the product is nonassociative.

For $x=a+cu+dv$, the two multiplication orders give $ux=au+dv$ and $xu=au$.

| Equation | Exact result | What the script checks |
| --- | --- | --- |
| $ux=v/3$ | One-dimensional family $x=v/3+cu$ | $v/3$ is a particular solution, and $u$ spans the nullspace of left multiplication by $u$. |
| $xu=v/3$ | Inconsistent | The row $[0,0,1]$ vanishes on the image of right multiplication by $u$ and evaluates to $1/3$ on the target. |

## Expected output

The script builds exact rational coordinates and verifies both certificates symbolically. A successful run prints:

```text
u*x = v/3: affine_family
Particular column (1,u,v): [0; 0; 1/3]
Nullspace column (1,u,v): [0; 1; 0]
x*u = v/3: inconsistent
Left-nullspace witness: [0, 0, 1]
Pairing with v/3: 1/3
```

[Back to the paper projects](../README.md)
