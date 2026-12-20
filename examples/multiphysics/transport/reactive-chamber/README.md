# Exothermic conversion in a sealed chamber

As a reagent turns into product, it releases heat. Higher temperature speeds up the reaction. Two runs separate this feedback from the effect of an uneven starting concentration.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [reactive-chamber.p](reactive-chamber.p).

## Verify the uniform case

One mole of A starts in a 1 m³ chamber. Every mole converted into B releases 10 J. With a volumetric heat capacity of 1 J/(m³·K), the temperature rise equals ten times the numerical value of B in mol/m³. The reaction rate constant starts at 1 s⁻¹ and doubles for a 10 K rise.

In the uniform case the numerical concentrations satisfy A + B = 1. Substitution in the reaction law gives dB/dt = (1 + B)(1 − B). With B initially zero the analytical solution is **B = tanh(t)**. The first run compares this reference with the stored amount at each saved time.

## Follow the nonuniform case

The second run starts with more A on the left. The list `"A,B"` and coefficients `[-1,1]` consume one A for each B produced. The heat source uses the same rate multiplied by the energy released per mole. Both species and heat have the same diffusivity, so the local temperature relation holds as the fields spread.

The assertions check conservation of the initial amount, agreement between the heat and product histories at every node, and the final integrated source rates. The coefficients are illustrative. Try halving the time step and compare the first run with the analytical solution.
