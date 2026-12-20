# Electrothermal feedback in a quadratic sheet

Compare a conducting sheet that changes its electrical conductivity as it heats with a sheet that retains its initial conductivity.

Open [project.pprj](project.pprj), select [quadratic-joule-heating.p](quadratic-joule-heating.p) and choose **Run File**.

## Predict the feedback

The voltage drop across the square is 2 V. The horizontal field satisfies the current equation when $\sigma=1+0.2(T-300)$ depends only on height. The local heat source is $4\sigma$. Both horizontal edges are held at 300 K and thermal conductivity is 1 W/(m·K). With $k=\sqrt{0.8}$ the solution is

$$T(y)=295+5\frac{\cos(k(y-1/2))}{\cos(k/2)}.$$

Integrating the electrical loss gives $8\tan(k/2)/k$ W through the unit volume. The script checks this value, both fields and the final heat balance.

## Read the centreline plot

The second panel compares two temperature rises. The frozen material yields the parabola $2y(1-y)$. The coupled curve lies higher because the hot sheet carries more current at the imposed voltage.

Related project · [A transient resistor with declining conductivity](../../electricity/temperature-dependent-resistor/README.md)
