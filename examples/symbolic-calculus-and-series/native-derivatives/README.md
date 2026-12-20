# Native derivatives and Hessians

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`main.p`](main.p) | Evaluate a coordinate Jacobian with `jacobian`. |
| [`pentarnion_partials.p`](pentarnion_partials.p) | Evaluate a coordinate Jacobian with `jacobian`. |
| [`ode_partials.p`](ode_partials.p) | Evaluate a coordinate Jacobian with `jacobian`. |

## Project notes

Open `project.pprj` and run `main.p`, then `pentarnion_partials.p`. Both scripts are also valid penta-run inputs. The first call compiles a cached DLL/SO; tic/toc automatically excludes its build time. The callback body is always native, including explicit finite-difference mode; the solver never interprets it.

Expected principal `main.p` results:

```text
gradient = [19.6; -8]
Hessian = [1170,-480; -480,200]
H*[0.3;-0.7] = [687; -284]
partial objective /partial a = 0.0016
residual Jacobian = [4,1;2,-6]
J*[2;-1] = [7;10]; J' *[2;-1] = [6;8]
explicit-flow initial-value partial = exp(-0.5)
```

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
