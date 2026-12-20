# Voltage and temperature in a strip

Open [project.pprj](project.pprj) in Pentarnion Studio and run [builder-joule-heating.p](builder-joule-heating.p) with **Run File**.

Choose **Modelling → Open from Editor** to inspect the declarations. Choose **Solve** to inspect the fields.

Use **Compare** to show potential and temperature together. The potential drops linearly. Constant dissipation and two 300 K end faces produce a parabolic temperature rise. The midpoint rise approaches `voltage^2/8` kelvin under these unit conductivities.
