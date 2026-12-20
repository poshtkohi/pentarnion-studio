# Natural frequencies and forced vibration of a square membrane

Open [project.pprj](project.pprj) in Pentarnion Studio and run [elastic-membrane.p](elastic-membrane.p) with **Run File**.

A square membrane is fixed along its rim. The first panel shows its mass-normalised fundamental mode. The second shows the largest transverse displacement amplitude among the nodes for each driving frequency.

## Check the first mode

For a square of side $L$ under uniform tension $T$ with mass per area $\rho$, the first mode is proportional to $\sin(\pi x/L)\sin(\pi y/L)$. Its natural frequency is

```math
f_{11}=\frac{1}{2L}\sqrt{\frac{2T}{\rho}}.
```

With $L=1$ m, $T=8$ N/m and $\rho=4$ kg/m² this gives 1 Hz. The quadratic mesh should reproduce that frequency to within 0.01 Hz. The next two frequencies approach the same value because the square is symmetric. A mesh can split the pair slightly.

## Read the response

Positive `tension` selects the transverse membrane model. The first component represents deflection perpendicular to the sheet. The uniform pressure amplitude of 0.04 Pa drives the harmonic study. The mode calculation ignores this load. A mass damping coefficient of 0.3 per second keeps the forced response finite near resonance.

The sweep samples 21 frequencies. The test checks that the amplitude at 1 Hz exceeds both endpoints. The plotted mode has an arbitrary sign and a mass normalisation, so its colours do not represent the forced displacement in millimetres.
