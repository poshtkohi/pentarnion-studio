# Quadratic diffusion and quaternion rotation

A quadratic field has four real coordinates at each degree of freedom. Diffusion reduces a spatial mode while a unit quaternion rotates the coordinates.

Open [project.pprj](project.pprj), select [quadratic-quaternion-diffusion.p](quadratic-quaternion-diffusion.p) and choose **Run File**.

## Check the multiplication order

Write $n=(2i+j)/\sqrt{5}$ and $q_0=1+i+j+k$. The source is $nq$. At time $t$ the exact solution is

$$q(x,t)=\left(1+0.5e^{-0.1\pi^2t}\cos(\pi x)\right)(\cos t+n\sin t)q_0.$$

The script assembles the source component by component and builds an independent reference with the Hamilton product. Reversing the multiplication would change the result.

## Inspect the two checks

The map shows the $j$ component on the final grid. The four lines are spatial integrals. With no boundary flux the integrated quaternion undergoes a pure rotation. Check the drift in its squared Euclidean norm and the maximum error across all coordinates.

Related project · [Linear elements with adaptive refinement](../adaptive-quaternion-diffusion/README.md)
