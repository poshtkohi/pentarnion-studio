# Compression of a hyperelastic specimen

Compress a unit square by 10% while keeping its width fixed. Five stationary load increments reach the final deformation. The script solves the same problem using an explicit stored-energy expression.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [hyperelastic-compression.p](hyperelastic-compression.p) with **Run File**.

## Check the reaction from the energy

For vertical stretch $s$, the deformation gradient is diagonal with entries $1,s,1$. The Neo-Hookean energy per initial volume becomes

$$
W(s)=\frac{\mu}{2}\left[(2+s^2)s^{-2/3}-3\right]+\frac{K}{2}(s-1)^2.
$$

The script differentiates this one-variable expression by hand for its reference. At $s=0.9$, the top reaction equals the derivative times the initial area of 1 m². A negative result means a downward force. Compare both models against this value and check that the volume ratio is 0.9. The drawing uses the physical displacement.

The right panel compares the computed reaction at successive prescribed heights with the tangent prediction. The two curves initially follow the same slope. At 10% compression the nonlinear model needs a greater force.
