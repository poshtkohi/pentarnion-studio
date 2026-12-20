# Anisotropic heat conduction in a plate

Open [project.pprj](project.pprj) in Pentarnion Studio and run [anisotropic-conduction.p](anisotropic-conduction.p).

The top and bottom of a square plate are insulated. Its temperature nevertheless drops by 10 K from bottom to top. The left panel shows the direction of the temperature gradient. The right panel measures the transverse drop along the vertical centreline.

## Conductivity tensor

The plate has a constant, symmetric, positive definite conductivity tensor in W/(m K).

$$
K=\begin{bmatrix}4&1\\1&2\end{bmatrix}.
$$

Supply the components in row order. In the weak equation `k_11` and `k_12` form the first row, while `k_21` and `k_22` form the second. The left and right edges have prescribed temperatures. The natural boundary condition on the other two edges is zero normal heat flux.

## Independent check

The linear field $T=300+20x-10y$ satisfies the two prescribed traces. Its flux is $-K\nabla T=(-70,0)$ W/m². That zero second component explains why the vertical temperature difference is compatible with insulated edges. The script checks the full field with `mpverify` and samples the temperature at 41 points along the centreline.
