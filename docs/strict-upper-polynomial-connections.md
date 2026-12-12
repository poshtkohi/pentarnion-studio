# Certified coupled sector connections

Set `strict_upper=1` in place of `split` in
[the polynomial sector connection operation](irregular-polynomial-connections.md)
to give a general strictly upper-triangular Laurent matrix \(G\) of
order \(2\) to \(8\). Give a coefficient row for every strict-upper entry,
including zero rows, in the order \((1,2),(1,3),\ldots,(n-1,n)\).
The existing Laurent exponents, complex coefficients, exact contour
vertices and decay ray options apply. `max_steps` accepts 1 to 4096 finite
Taylor steps and defaults to 1024.

Write \(Y=E W\), where \(E=\operatorname{diag}(e^{P_i})\).
Then \(W'=A(u)W\) with \(A_{ij}=G_{ij}e^{P_j-P_i}\).
All products of \(n\) strictly upper-triangular matrices vanish, even
when the factors are different. The frame tending to \(I\) on each ray
therefore has a finite Dyson expansion. The connection \(Y_B=Y_A C\)
is obtained by composing transport from infinity on B to the cutoff on
B, along the finite oriented bridge to the cutoff on A, then to
infinity on A.

Use the largest of the per-entry certified cutoffs on each ray. The
sum of the entrywise absolute tail integrals bounds
\(L=\int\|A(u)\|\,|du|\) on that remaining ray. For each connected
matrix entry, the absolute error of its tail factor around the
identity is bounded by
\[
 \sum_{k=d_{ij}}^{n-1} \frac{L^k}{k!},
\]
where \(d_{ij}\) is the shortest coupling path from \(i\) to \(j\).
A missing path gives an exact zero. Products of complex interval
matrices enclose the composition of both tails and the finite contour.

For a finite step \(u=u_0+h t\) the kernel bounds
\(\|h A(u_0+h t)\|\) on \(|t|\le 2\) by 8 with complex ball arithmetic.
It subdivides segments when necessary and verifies that each Laurent
pole is outside the integration segment. The Dyson expansion bounds
the local fundamental matrix on the disk by
\(\sum_{k=0}^{n-1}16^k/k!<2^{17}\). Cauchy's coefficient estimate bounds
the remainder at \(t=1\) after degree \(N\) by \(2^{17-N}\). The retained
coefficients follow from the upper-triangular equations
\[
 F'_{ij}=(hA)_{ij}+\sum_{i<k<j}(hA)_{ik}F_{kj},
 \qquad F_{ij}(0)=0 \quad (i<j).
\]
The kernel applies the local matrices in contour order. The
`transport_steps` and `longest_coupling_chain` fields record successful
finite steps and graph depth. If the reported outcome is a tail or
transport limit, the report contains no connection enclosure.

The [script](../examples/symbolic-polynomials-and-ideals/strict-upper-polynomial-connections/certify-iterated-sector-connection.p)
and [worksheet](../examples/symbolic-polynomials-and-ideals/strict-upper-polynomial-connections/certify-iterated-sector-connection.pw)
check a length-three Gaussian coupling and a noncommuting pair where
the intermediate coupling integrates to zero but its iterated
contribution is nonzero. The solver requires common strict decay on
both rays for every active edge and assumes a supplied triangular
representation.
