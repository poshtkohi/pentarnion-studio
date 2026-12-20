# Diffusion and conversion in a sealed chamber

A first-order reaction converts A into B while diffusion smooths an initial concentration gradient. Use separate checks for the spatial profile, reaction rate and total amount.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [adaptive-reaction-diffusion.p](adaptive-reaction-diffusion.p) and choose **Run File**.

## Derive a reference

Both species diffuse at $D=0.1$ m²/s in an insulated unit square with unit thickness. The reaction rate constant is $1$ s⁻¹. Initially A has concentration $1+0.5\cos(\pi x)$ and B is absent. Zero normal flux on each side gives

$$
A(x,t)=e^{-t}\left[1+\tfrac12 e^{-0.1\pi^2t}\cos(\pi x)\right].
$$

The script compares the final nodal concentrations with this expression. It checks every saved amount against $M_A(0)e^{-t}$ and verifies that $M_A+M_B$ stays constant. Using the initial numerical amount removes the starting quadrature discrepancy from the amount test.

## Keep time and space separate

Each refinement repeats the full second with the same 21 reporting times. Adaptive BDF controls the time steps on each fixed mesh. Gradient recovery guides the spatial refinement.

The panels show the remaining reactant and the conversion history on the final mesh. Tighten `rtol` and `atol` first if the amount test fails when changing the parameters.

Related project · [Quaternion diffusion with left multiplication](../../algebra-valued-fields/adaptive-quaternion-diffusion/README.md)
