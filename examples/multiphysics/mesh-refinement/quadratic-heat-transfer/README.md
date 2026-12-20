# Quadratic temperature in a heated plate

How much accuracy does a second-order field buy on the same triangles? The temperature between two fixed walls is exactly quadratic.

Open [project.pprj](project.pprj), select [quadratic-heat-transfer.p](quadratic-heat-transfer.p) and choose **Run File**.

## Predict the solution

The horizontal edges are insulated. The vertical edges remain at 300 K. With conductivity 1 W/(m·K), the equation reduces to $-T''(x)=12$. Its solution is

$$T(x)=300+6x(1-x).$$

The maximum is 301.5 K at the centre and the mean is 301 K. A quadratic triangular element can represent this profile throughout the plate. The heat flux $-T'(x)=12x-6$ W/m² gives 6 W of outward power at each of the two vertical walls for unit area. The two powers add to the 12 W source.

## Inspect the two panels

The field map shows the P2 solution. The second plot compares the P1 and P2 errors at 65 points on a horizontal slice. A P2 curve on the axis indicates agreement at the plotted scale. Check the numerical discrepancy, the mean and the heat balance in the Command Window.

Next · [Compare convergence for a nonpolynomial profile](../quadratic-convergence/README.md)
