# Fast conversion and slow diffusion

Track the short-lived intermediate in a sealed reactor. The first reaction is a thousand times faster than the second, and diffusion smooths the spatial pattern as the reactions proceed.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [stiff-reaction-diffusion.p](stiff-reaction-diffusion.p) and choose **Run File**.

## Two time scales

Species A becomes B at $k_1=500$ s⁻¹. B becomes C at $k_2=0.5$ s⁻¹. Each `mpreaction` uses the same rate for consumption and production. All three diffusivities are 0.05 m²/s. The initial concentration of A is $1+0.5\cos(\pi x)$ mol/m³, with B and C initially absent.

The left panel shows B at 2 s. The right panel uses a logarithmic time coordinate to show both the 2 ms and 2 s scales. Time zero is included in the checks and omitted from the logarithmic plot.

## Independent checks

The insulated boundary removes the diffusion term from the integrated equations. Let $N_0$ be the measured initial amount on the mesh. The exact amounts are

$$
N_A(t)=N_0e^{-k_1t},\qquad
N_B(t)=N_0\frac{k_1}{k_1-k_2}\left(e^{-k_2t}-e^{-k_1t}\right).
$$

The script compares A and B against these predictions at every saved time. It also checks that $N_A+N_B+N_C=N_0$. These tests cover the integrated amounts. A separate mesh refinement study would be needed to quantify local concentration errors.

Explore a [temperature-dependent reaction](../reactive-chamber/README.md) next.
