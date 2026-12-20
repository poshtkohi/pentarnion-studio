# Joule heating in a graded sheet

A voltage across a graded conductor produces more heat near its upper edge. Use the electrical solution to drive the thermal problem and check the coupled result with a known cubic temperature profile.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [adaptive-joule-heating.p](adaptive-joule-heating.p) and choose **Run File**.

## Predict the heating

Two electrodes at 2 V and 0 V bound a unit square. Its conductivity is $\sigma(y)=1+4y$ S/m. The exact potential $V=2(1-x)$ yields the heating rate

$$
Q = \sigma |\nabla V|^2 = 4+16y.
$$

For a thickness of 1 m, integrating the rate gives 12 W. The thermal conductivity is 1 W/(m·K), with the top and bottom edges held at 300 K. The exact steady profile is

$$
T(y)=300+\frac{14}{3}y-2y^2-\frac{8}{3}y^3.
$$

## Interpret the result

The left panel shows the final temperature. The right panel compares 41 interpolated values on the centreline with the cubic profile. The script checks the voltage, total Joule power, thermal balance and maximum nodal temperature discrepancy separately.

The stopping test limits the change in peak temperature to 0.015 K. Setting `spatial_rtol=0` makes that test independent of the 300 K offset. A separate `field_rtol=5e-5` limits the relative change in each field. A small change in the peak alone could miss significant changes elsewhere in the sheet.

The residual indicator weights the distributed heating on each element. Compare the pattern of refinement with `indicator="jump"` to see how estimated heat-flux discontinuities affect marking.

Related project · [Two temperatures at a thermal interface](../multilayer-interface-refinement/README.md)
