# Joule heating in a uniform strip

A 2 V supply drives current through a 2 mm strip. Each end is held at 300 K. How hot does the centre become?

Open [project.pprj](project.pprj) in Studio and run [joule-heating.p](joule-heating.p). The two panels show voltage and temperature on the same planar mesh. The 1 mm thickness sets the out-of-plane extent.

1. The electrical study gives 10 mA. The terminals deliver 0.02 W.
2. Dividing the power by the volume gives a heat source of 10⁷ W/m³. The script checks that every triangle has this loss using the local current density squared divided by conductivity.
3. The thermal study removes the same power through the ends. The expected temperature rise at position x is **q x (L − x) / (2 k)**, with q the volumetric heating rate, L the strip length and k the thermal conductivity. The midpoint reaches **302.5 K**.

The script transfers power in one direction. Both conductivities are constant. A tapered strip or a hole would produce nonuniform heating and would require a spatial source. The element check guards against using the uniform approximation in such cases.
