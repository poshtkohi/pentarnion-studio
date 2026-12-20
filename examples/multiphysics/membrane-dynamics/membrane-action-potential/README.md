# Hodgkin-Huxley action potential

A current density of 20 µA/cm² acts from 1 to 2 ms. The Hodgkin–Huxley model starts at −65 mV with each gate at its steady value. The model uses the 6.3 °C rate laws, with positive voltage measured inside relative to outside.

Open [project.pprj](project.pprj), select [membrane-action-potential.p](membrane-action-potential.p) and choose **Run File** for both plots. In **Modelling → Open from Editor**, choose **Run Checks** to inspect the fields and verification output.

## Read the spike

Sodium activation $m$ rises quickly, sodium availability $h$ falls and potassium activation $n$ rises more slowly. The sodium current scales with $m^3h$ and the potassium current with $n^4$.

The script checks one upward crossing of 0 mV, a peak between 40 and 41 mV, a subsequent minimum below −75 mV and the discrete current balance. Halve `dt` to compare the peak with the default 0.01 ms step. All patches receive the same input.

The equations follow [Hodgkin and Huxley (1952)](https://doi.org/10.1113/jphysiol.1952.sp004764) in the shifted voltage convention.
