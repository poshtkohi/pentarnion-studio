# Mixed-order transport with refinement during conversion

A reactant diffuses and converts to a product in a sealed square. Refine twice while the system evolves. Test whether the numerical amount stays constant across the changes.

Open [project.pprj](project.pprj), select [mixed-order-reaction-diffusion.p](mixed-order-reaction-diffusion.p) and choose **Run File**.

## Choose the two spaces

The order vector `[2,1]` follows the study list `"A,B"`. The reactant uses a quadratic field and the product uses a linear field. The two arrays have different lengths. Compare their independently integrated amounts, or probe the same physical coordinates.

## Track the inventory

With reaction rate $A$ and insulated edges, the total amount is constant and the remaining fraction of A is $\exp(-t)$. The spatial reference for the reactant is

$$A(x,t)=e^{-t}\left(1+0.5e^{-0.1\pi^2t}\cos(\pi x)\right).$$

The left panel shows A after one second. The right panel follows all three amounts. Inspect `adapt_history` for the two changes at 0.25 s and 0.5 s. The numerical checks distinguish conservation, rate accuracy and final field accuracy.

Compare · [Repeat a transient on successively finer fixed meshes](../adaptive-reaction-diffusion/README.md)
