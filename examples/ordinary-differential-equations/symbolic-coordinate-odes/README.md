# Symbolic coordinate transformations of ODEs

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`pentarnion-square-polar-charts.p`](pentarnion-square-polar-charts.p) | Work with symbolic ordinary differential equations with `symode`. |
| [`moving-affine-chart.p`](moving-affine-chart.p) | Work with symbolic ordinary differential equations with `symode`. |
| [`native-trajectory-reconstruction.p`](native-trajectory-reconstruction.p) | Work with symbolic ordinary differential equations with `symode`. |

## Project notes

Open `project.pprj` in Pentarnion Studio, then run either source file. The symbolic workflow module must be available in the Studio build.

`pentarnion-square-polar-charts.p` displays the five coefficients of p'=p\*p and its exact rewrites in hyperspherical and split-polar coordinates. The hyperspherical system has r'=r^2\*cos(theta1), theta1'=r\*sin(theta1), and three constant angles. The split-polar system has s'=s^2-r1^2-r2^2, r1'=2\*s\*r1, r2'=2\*s\*r2, and two constant angles. The last model uses a fixed, nonorthogonal positive-definite Gram matrix and metric radius for p'=2\*p. It gives r'=2\*r with constant angles.

`moving-affine-chart.p` rewrites a stationary system in coordinates x=u+2\*t and y=v-3\*t. It gives u'=-2 and v'=3, prints the two exact trajectory residuals, and checks the forward and inverse maps at t=0.5.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
