# Native global sensitivity and interaction screening

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`morris_screening.p`](morris_screening.p) | Morris effects are derivatives over normalized input intervals, not physical units. |
| [`sobol_interactions.p`](sobol_interactions.p) | Global variance-based indices for independent uniform inputs. |
| [`pentarnion_input_screening.p`](pentarnion_input_screening.p) | Five coefficient coordinates are independent declared inputs of one Pentarnion. |

## Project notes

Run `morris_screening.p`, `sobol_interactions.p` or `pentarnion_input_screening.p`. Accepted syntax: sensitivity(model,lower,upper\[,options\]). Bounds correspond to 1..32 flattened real input coordinates. One Pentarnion contributes all five coefficients in (1,i,j,k,ell) order. The variable coordinates must complete the leading declared real/Pentarnion arguments; optional parameters binds trailing fixed arguments. A model returns one explicitly chosen real scalar summary. The body is compiled and cached in the existing native compiler; changing bounds, fixed runtime parameters, seed or sampling settings reuses an unchanged body. The optional penta\_sensitivity DLL/SO contains the numerical experiment loops. No interpreter/AST evaluation happens inside native sampling workers.

Distribution assumption: all variable coordinates are independent uniforms on finite strictly increasing intervals. Correlated inputs, alternative distributions, conditional/group indices and dependent-data observation noise are not supported. These are global input sensitivity estimates, not parameter-identifiability or confidence claims about a fitted scientific model.

method="morris": samples is the number of randomized grid trajectories. levels must be even in4..100 (default6). Each trajectory uses dimensions+1 evaluations. mu is the signed mean, mu\_star the mean absolute elementary effect, sigma the sample dispersion. Effects divide by the normalized grid step Delta=p/\[2(p-1)\], so they measure changes across an input's unit interval, including its physical range width. Dispersion can reflect nonlinearity/interactions, not statistical noise certainty. No Morris bootstrap interval is claimed in this version.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
