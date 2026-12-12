# Exact measured differential jet fibers

`sympoly("differential_jet_fiber",[F;H],X,options(measured=Y[,parameters=P]))`
checks exact recorded output data against autonomous rational ODEs.
Put the dynamics in the first portion of the column, followed by one
or two observations. Use one row per observation in `Y`, with columns
of consecutive derivative orders zero through three. Supply exact
rational measurements. Use `symexactmatrix` for decimal source that
must stay exact. List unknown constant parameters in `P`. The state
and parameter count together is limited to five.

The kernel computes the Lie derivatives and imposes their values from
`Y`. It retains original source nonzero conditions and localizes all
rational denominators before computing the finite radical and exact
real and complex point counts. `localization_guard` is the exact
polynomial required to be nonzero. `value` is a Gröbner basis for the
finite compatible set in the original state and parameter coordinates.
The measured equations and exact trace certificates are in `data`.
Multivariate fraction normalization uses FLINT when required.

A positive-dimensional complex fiber leaves real compatibility
unresolved. Finite counts describe exactly the supplied observation
jet. Multiple candidates can disagree at higher derivatives or later
times. Uniqueness for these measurements does not establish global
identifiability for the full model family. The operation supports
rational source guards of the form nonzero and excludes source poles
even after symbolic cancellation.

[Example project](../examples/symbolic-calculus-and-series/exact-measured-jet-fiber)
[Finite radical and trace analysis](finite-polynomial-radical.md)
