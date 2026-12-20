# Nonlinear load continuation

Increase the forcing of a diffusion problem in six increments. A positive cubic reaction opposes the applied source. The final plot shows the solution at load 3 and the error in its spatial integral at every load.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [nonlinear-continuation.p](nonlinear-continuation.p).

## Choose a solution before solving

On the unit square with zero boundary values, choose the field

$$
u(x,y;L)=16Lx(1-x)y(1-y).
$$

This field has value $L$ at the centre. Substitute it into the equation $-\Delta u+u^3=f$ to obtain the source in the script. The two gradient terms in `mpweak` multiply the test-function derivatives. The value term multiplies the test function itself.

## Read the checks

- The exact integral is $4L/9$. At the last load it equals $4/3$.
- The Command Window prints one row per load. A zero Newton count at the first load is expected because the initial field already solves the unforced problem.
- `mpverify` compares the final field with the manufactured polynomial. Even after the nonlinear residual has fallen below its tolerance, the finite-element approximation has a spatial error.

Reduce the mesh size from 0.095 to 0.06 and compare the two integral error curves. Then keep the mesh fixed and increase the number of load points from 7 to 13, updating the sample-count assertion. Finer continuation steps change the initial guess for each solve.
