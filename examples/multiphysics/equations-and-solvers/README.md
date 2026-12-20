[Multiphysics Modelling](../README.md) / Equations and solvers

# Equations and solvers

Write a balance law in different forms, impose constraints and test numerical solutions against a known field.

Open `project.pprj` in the chosen folder, select the script and choose **Run File**. The project guide gives the assumptions and the numerical checks.

| Project | What to check |
| --- | --- |
| [One balance law in general and coefficient form](general-and-coefficient-pde/) | Recover the same linear profile from the two forms of the equation. |
| [Poisson equation in weak form](weak-poisson/) | Test the sign of a distributed source. |
| [A Neumann problem with a prescribed mean](global-mean-constraint/) | Remove the constant ambiguity of a Neumann problem. |
| [Heat exchange between nonmatching meshes](nonmatching-heat-exchange/) | Conserve energy between independent meshes. |
| [Nonlocal feedback between separated regions](nonlocal-feedback/) | Connect separated regions through their means. |
| [Matrix-free nonlinear diffusion](matrix-free-diffusion/) | Compare GMRES with and without multigrid. |
| [Manufactured solution and parameter sensitivity](manufactured-convergence/) | Measure error, convergence and sensitivity. |
