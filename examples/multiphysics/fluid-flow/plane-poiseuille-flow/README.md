# Plane Poiseuille flow between fixed walls

Predict the pressure drop required to sustain a parabolic velocity profile. A unit-thick planar channel is 3 m long and 1 m high. Both ends receive the exact velocity. The other edges are fixed walls.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [plane-poiseuille-flow.p](plane-poiseuille-flow.p) with **Run File**.

## Recover the pressure gradient

At viscosity 1 Pa s the axial balance gives $dp/dx=d^2u/dy^2=-8$ Pa/m. Integrating $u=4y(1-y)$ gives a downstream rate of $2/3$ m³/s. The pressure datum is arbitrary, so the script takes a difference over 2.5 m. The inlet and outlet have opposite outward normals.

The velocity and pressure fit in the quadratic and linear approximation spaces exactly. Repeat with a different mesh size to see how close the errors stay to solver accuracy.
