# Temperature in a composite sphere

A solid core generates heat inside a cooler shell. Finite contact conductance allows two temperatures at the same radius. How far does the centre rise above the prescribed outer temperature of 300 K?

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [composite-thermal-sphere.p](composite-thermal-sphere.p). The first panel cuts away part of the coating for display. The calculation uses the full, uncut spheres. The second panel compares the computed profile along the positive z axis with a radial solution.

## Predict the three temperature drops

The core has radius 0.5 m, conductivity 1 W/(m·K) and a uniform source of 96 W/m³. The outer radius is 1 m and the shell conductivity is 4 W/(m·K). At the joint, each square metre transfers 8 W for every kelvin of temperature difference.

| Path, moving inwards | Temperature rise | Reason |
| --- | ---: | --- |
| Outer surface to inner side of coating | 1 K | The shell carries the generated power of 16π W. |
| Across the joint | 2 K | The outward flux of 16 W/m² divided by the contact conductance gives the jump. |
| From the outer edge of the core to the centre | 4 K | Uniform generation gives a quadratic profile. |

With r measured in metres, the exact temperatures in kelvin are **307 − 16r²** in the core and **300 + (1/r − 1)** in the shell. At r = 0.5 m the two values are 303 K and 301 K.

## Read the numerical checks

Each field owns its own degrees of freedom at the joint. `mptransfer` couples them with a rate proportional to their difference. `mpjump` checks all pairs of interface values. `mpprobe` samples both fields at the north pole of the core, which is why the plot has two points at one radius.

The triangulated core has slightly less volume than the ideal ball. The script checks extracted heat against **96 times the meshed core volume** and separately compares the temperatures to the continuous solution. At a target size of 0.135 m, expect about 306.89 K at the centre. Try 0.15 m for a coarser mesh and compare both the heat produced and the maximum sampled error. Both `mpprobe` calls take six points at once. Each column of the result corresponds to one row of the supplied coordinates.

See [current across three conducting layers](../../electricity/multilayer-conductor/README.md) for a flat-interface problem with an exactly representable solution.
