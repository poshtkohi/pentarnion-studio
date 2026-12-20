# Joule heating in an electrothermal actuator

A voltage difference creates heat, and the hot bar extends. The study passes the temperature field to mechanics in one direction. Motion does not change the electrical geometry.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [electrothermal-actuator.p](electrothermal-actuator.p) with **Run File**.

## Follow the power into the extension

A field of 2 V/m in a material of conductivity 20 S/m produces 80 W/m³. The modelled half-bar has volume 0.5 m³ at unit thickness, so it receives 40 W. With both ends at 300 K, the middle reaches 340 K. The profile in metres is $T(x)=300+40x(2-x)$.

Integrating thermal strain gives a mean end extension of about 1.067 mm. The script compares this with a line of probes halfway up the half-bar and allows 2% at the end. The deformed picture uses 150-fold magnification.

The profile compares the heated bar against a uniformly heated bar with the same mean temperature. Their tips move nearly the same distance, but the axial strain varies in the Joule-heated bar. The drawing uses independent scales along the two coordinate axes.
