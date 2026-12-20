# Diffusive mixing in a microchannel

Compare two solutes in a 1 mm long microchannel. The upper and lower parts of the inlet carry different concentrations. A smooth transition avoids a concentration jump at the centre.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [microfluidic-mixer.p](microfluidic-mixer.p) with **Run File**.

## Measure the outlet contrast

The diffusivities are $10^{-9}$ and $10^{-8}$ m²/s. The channel depth is 100 µm, the height is 400 µm and the peak speed is 1 mm/s. With the same time to travel downstream, faster diffusion should reduce the concentration contrast. The check compares the two wall values at the outlet and verifies conservation for the faster tracer.

Change the mesh size from 29 to 15 µm. Numerical diffusion can also reduce the apparent contrast. Compare both outlet curves before attributing a change to physical mixing.
