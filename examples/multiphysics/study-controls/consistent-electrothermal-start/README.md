# Consistent initial values for coupled current and heat

Connect an insulated strip to 3 V and ask the solver to calculate a consistent initial voltage. The supplied interior voltage guess is deliberately zero everywhere.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [consistent-electrothermal-start.p](consistent-electrothermal-start.p) and choose **Run File**.

## Separate the variables

The temperature stores energy and starts at 300 K. The electric potential is an algebraic variable that must satisfy current balance before heating begins. With uniform temperature the correct initial potential is $V(x)=3(1-x)$ volts on the unit square.

The left panel plots frame one. The script checks that the voltage has been corrected while every temperature node still has its prescribed initial value.

## Follow the feedback

The conductivity in S/m is $2/(1+0.05\theta)$, where $\theta=T-300$ in kelvin. The electric field deposits heat at a rate that decreases as the strip warms. For unit volumetric heat capacity and thermal insulation, the temperature stays spatially uniform. Integration gives

$$
\theta+0.025\theta^2=18t,\qquad
\theta(t)=20\left(\sqrt{1+1.8t}-1\right).
$$

The right panel compares the calculated temperature rise with the straight line for constant conductivity. The assertions compare the coupled result with the nonlinear formula at all saved times and check the final Joule power.

For a related study with a supplied initial voltage profile, see [temperature-dependent resistor](../../electricity/temperature-dependent-resistor/README.md).
