# Compiled Newtonian, Lagrangian and Hamiltonian mechanics

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`newton_kepler_verlet.p`](newton_kepler_verlet.p) | A planar central force with explicitly position-only compiled callback. |
| [`lagrangian_pendulum.p`](lagrangian_pendulum.p) | Compiler AD2 supplies Lq, Lv, Lvv, Lvq and Lvt; no handwritten equations. |
| [`hamiltonian_midpoint.p`](hamiltonian_midpoint.p) | The second input is canonical momentum, explicitly distinct from velocity. |
| [`pentarnion_ordered_force.p`](pentarnion_ordered_force.p) | All five real configuration coordinates are retained; product grouping is explicit. |

## Project notes

Native mechanics: bounded initial stages of second roadmap13A/B/C/D/F

Examples: `newton_kepler_verlet.p`, `lagrangian_pendulum.p`, `hamiltonian_midpoint.p`, `pentarnion_ordered_force.p`. The Qt-free optional penta\_mechanics DLL/SO uses compiled cached scalar/tuple model callbacks and compiler AD2; there is no AST interpretation inside time steps or Newton loops.

Syntax: mechanics(model,q0,second0\[,options\]). form is newton (default), lagrangian or hamiltonian. q0 and second0 contain the same1..8 real coordinates; a Pentarnion contributes all five coefficients in (1,i,j,k,ell) order. Real or Pentarnion callback groups are complete and separated. The leading callback argument is real time, followed by q and, when required, velocity or momentum; parameters binds trailing runtime arguments. Changing parameters/initials/numerical settings reuses unchanged native bodies. Products keep explicit operand grouping.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
