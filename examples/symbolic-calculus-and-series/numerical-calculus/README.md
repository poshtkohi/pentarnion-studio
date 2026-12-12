# Numerical calculus

Interpolate one-dimensional samples with `interp1`.

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open [`main.p`](main.p) and choose **Run File** (F5).

## Project notes

The example prints analytical checks and opens four calculus plots. The first ODE run may compile its cached equation.

Expected principal results:

```text
integral(x^3,0,1) = 0.25
integral(1+x*i+x^2*j,0,1) = 1 + 0.5*i + (1/3)*j
trapz(x,1+2*x) = 2
interp1([0,0.5,1],[0,1,0],0.25) = 0.5
diff([1,4,9,16]) = [3,5,7]
gradient of x^2+3y^2 at (2,3): gx=4, gy=18
laplacian(x^2+3y^2) = 8; divergence(2x,3y) = 5
deval at 0.0625 is approximately exp(-0.0625)*(1+i-j+ell)
```

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
