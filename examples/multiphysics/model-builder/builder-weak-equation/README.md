# Edit a weak equation on a square

Open [project.pprj](project.pprj) in Pentarnion Studio and run [builder-weak-equation.p](builder-weak-equation.p) with **Run File**.

Choose **Modelling → Open from Editor** to inspect the declarations. Choose **Solve** to inspect the fields.

Inspect the `mpweak` expression and homogeneous boundary condition. The exact solution is sin(πx) sin(πy). Compare its integral, 4/π², with the computed value. Reduce the mesh size to check convergence.
