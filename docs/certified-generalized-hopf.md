# Generalized Hopf certificates and exact cycle branch switching

Use `sympoly("certify_generalized_hopf",F,X,options(parameters=[mu;nu]))`
with a rational polynomial field, a state column of length two to six
and two independent unfolding parameters. The first two coordinates
are centered planar coordinates. Studio verifies the exact restriction
to the invariant plane of zero transverse states:
\[
 r'=r(\alpha+\beta r^2+\gamma r^4),\qquad \theta'=\omega .
\]
The coefficients \(\alpha,\beta\) must be affine functions of the input
parameters with an invertible joint Jacobian. Both \(\gamma\) and
\(\omega\) must be nonzero constants. A transverse block must have a
constant linearization on the plane with an exact Hurwitz certificate.

The kernel solves \(\alpha=\beta=0\) for the generalized Hopf point.
Writing \(s=r^2>0\), a double cycle occurs at
\(\alpha=\gamma s^2,\ \beta=-2\gamma s\).
The two rows of `value` give the coefficients of \(1,s,s^2\) for the
fold curve in the original parameter order. At the positive
`switch_radius2` (default \(1/16\)), it changes \(\alpha\) by
\(-\gamma(s/2)^2\) and independently verifies the two corresponding
cycle radii \(s/2\) and \(3s/2\). The exact values are reported as
`cycle_radii_squared` at `switch_parameters`. The outer branch is
stable for \(\gamma<0\). For \(\gamma>0\) the inner branch is stable.
These are exact branches of the verified radial restriction. For a
nonradial planar polynomial field use [mode="focus"](exact-planar-focus-bifurcation.md).
For two interacting elliptic modes use [the double-Hopf certificate](exact-double-hopf-modal-tori.md).

[Program and worksheet](../examples/dynamics-and-bifurcations/codimension-two-radial-bifurcation)

[Yu. A. Kuznetsov, Bautin bifurcation](https://var.scholarpedia.org/article/Bautin_bifurcation)
