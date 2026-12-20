# Quaternion diffusion with left multiplication

Follow a quaternion field as a spatial mode decays and each quaternion rotates. Check all four coordinates with a reference evaluated through Studio's built-in Hamilton product.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [adaptive-quaternion-diffusion.p](adaptive-quaternion-diffusion.p) and choose **Run File**.

## Preserve operand order

For $n=(2i+j)/\sqrt{5}$, the governing equation is

$$
\partial_t q=0.1\Delta q+nq.
$$

The square has insulated walls. All four initial coordinates have the profile $1+0.5\cos(\pi x)$. The script writes the four real source terms in the basis $1,i,j,k$. Left multiplication matters because $n$ and $1+i+j+k$ do not commute.

## Compare all four coordinates

The exact solution separates the spatial and quaternion factors.

$$
q(x,t)=\left(1+\tfrac12 e^{-0.1\pi^2t}\cos(\pi x)\right)
(\cos t+n\sin t)(1+i+j+k).
$$

The script evaluates this expression at 1 s and checks the largest coordinate discrepancy at every node. The two panels show the third coordinate, corresponding to $j$, and the four integrated coordinates through time.

The mesh history tracks the maximum of coordinate 3. The refinement process considers all four coordinates. Studio uses one-based indices for field coordinates and zero-based indices for `coeff`.

Related project · [Diffusion and conversion in a sealed chamber](../../mesh-refinement/adaptive-reaction-diffusion/README.md)
