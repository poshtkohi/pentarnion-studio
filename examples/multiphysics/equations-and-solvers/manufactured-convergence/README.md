# Manufactured solution and parameter sensitivity

Open [project.pprj](project.pprj) in Pentarnion Studio and run [manufactured-convergence.p](manufactured-convergence.p) with **Run File**.

## Manufacture the problem

The chosen field $u=g[x(1-x)+y(1-y)]$ satisfies $-\Delta u=4g$. Its trace varies along every side. Both the load and the essential boundary data depend on the same parameter. At $g=1$ the exact integral is $1/3$.

## Read the evidence

The left panel shows the finest solution. The right panel plots the integrated field error against a representative spacing $h=1/\sqrt{N}$ on the unit square, using logarithms on both axes. `mporder` estimates the slope by least squares. A slope near two is expected for this smooth solution on linear triangles.

`mpverify` reports the integrated error and maximum nodal difference separately. `check_tangent` checks the state derivative. The sensitivity instead uses two perturbed solves with $g=1\pm 10^{-4}$. It should agree with the unperturbed solution because the whole discrete problem scales linearly with $g$.
