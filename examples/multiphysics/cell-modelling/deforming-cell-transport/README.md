# Transport between a deforming cell and its membrane

Open [project.pprj](project.pprj) in Pentarnion Studio, select [deforming-cell-transport.p](deforming-cell-transport.p) and choose **Run File**.

A sphere stretches by 20% in the horizontal direction and contracts by 10% in the vertical direction. Its volume and surface area change at different rates. The initial concentration is larger on the positive x side, so the bound tracer develops a spatial pattern.

Bulk concentration $c$ has units mol/m³ and surface density $s$ has units mol/m². The exchange flux into the membrane is $0.10c-0.04s$ in mol/(m² s). Both fields diffuse on their respective moving supports. Each step uses the same integrated flux with opposite signs in the two equations.

Inspect the surface at 1 s and the total amount through time. Individual concentrations can change even with zero exchange because the domain stretches. The closed system conserves the sum of both inventories. The dimensions and coefficients illustrate transport and do not represent measurements from a particular cell.
