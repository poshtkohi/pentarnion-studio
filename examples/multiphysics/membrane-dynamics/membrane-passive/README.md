# Passive membrane charging

The same inward current density of 1 µA/cm² charges independent patches on a square. Capacitance increases from 1 to 2 µF/cm² along the x direction. There is no lateral current between patches.

Open [project.pprj](project.pprj), select [membrane-passive.p](membrane-passive.p) and choose **Run File** for both plots. In **Modelling → Open from Editor**, choose **Run Checks** to inspect the fields and verification output.

## Compare the two edges

The resting voltage is −65 mV and leak conductance is 0.1 mS/cm². Each patch approaches −55 mV with time constant $C_m/g_L$. After 10 ms the left edge reaches −58.6788 mV and the right edge reaches −61.0653 mV. The script checks both voltages against the exact charging law.

Inspect the final voltage field in **Results**. The traces show the patch at minimum x. A larger capacitance slows charging without changing the eventual voltage.
