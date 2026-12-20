# Linear and quadratic convergence for a smooth source

Compare three strategies for computing the mean temperature. Uniform refinement repeats the solve with smaller triangles at a fixed order. An hp study can also increase the order of selected cells.

Open [project.pprj](project.pprj), select [quadratic-convergence.p](quadratic-convergence.p) and choose **Run File**.

## Check against the exact mean

The heated square has insulated horizontal edges and vertical edges fixed at 300 K. Conductivity is 1 W/(m·K). The source $\pi^2\sin(\pi x)$ gives $T=300+\sin(\pi x)$ K and mean $300+2/\pi$ K.

The map shows the hp solution. The graph compares the base-10 logarithm of the absolute mean errors for two uniform sequences. A floor of $10^{-14}$ K keeps the logarithm finite. The P2 study has more degrees of freedom per triangle, so a comparison by level alone does not establish computational cost.

## Interpret the goal estimate

The hp run uses the mean as its goal. Read `hp_history` to see which changes the solver attempted, then compare the final mean directly with the known integral. The signed estimate is a guide to refinement. It does not certify the error.

Related project · [An exactly quadratic profile](../quadratic-heat-transfer/README.md)
