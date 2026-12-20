# Voltage clamp and ionic currents

Every patch follows the same voltage command. The clamp holds −65 mV, steps to −20 mV at 1 ms and returns to −65 mV at 6 ms. Sodium and potassium channel densities double from left to right. Leak conductance stays uniform.

Open [project.pprj](project.pprj), select [membrane-voltage-clamp.p](membrane-voltage-clamp.p) and choose **Run File** for both plots. In **Modelling → Open from Editor**, choose **Run Checks** to inspect the fields and verification output.

## Separate ionic and capacitive currents

Inspect the **ionic_current** field at 2 ms. Each patch has the same gating history, but the channel currents differ with density. The left-edge traces show the early inward sodium current and delayed outward potassium current.

The ideal voltage jump gives a capacitive impulse. Studio displays its charge divided by the preceding sample interval. With a capacitance of 1 µF/cm², the two jumps transfer +45 and −45 nC/cm². The script checks both charges at the supplied 0.01 ms step. If you change the step, adjust the sample indices too.
