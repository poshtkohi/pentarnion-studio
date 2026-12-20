# Chemical swelling in a concentration gradient

A concentration gradient produces local expansion and contraction. The prescribed edge concentration comes from a harmonic polynomial. This gives an independent check of both displacement components.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [chemical-swelling.p](chemical-swelling.p) with **Run File**.

## Check compatibility

The stationary field is $c=2+x^2-y^2$ in mol/m³. Each in-plane normal strain is $\beta(c-2)$ with $\beta=0.003$ m³/mol. The following displacement has zero shear strain and satisfies both roller constraints.

$$
u_x=\beta(x^3/3-xy^2),\qquad u_y=\beta(x^2y-y^3/3).
$$

The quadratic concentration is representable on this mesh. The cubic displacement is approximate. The left panel magnifies motion 100 times. The right panel shows both signed errors along the midline in micrometres.
