# Steady current through a conducting block

A 1 V potential difference drives a steady current through a 2 mm block with a uniform conductivity of 10 S/m. The two terminal faces are 1 mm² each. The four side faces are electrically insulated.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [conducting-block.p](conducting-block.p). The script uses OpenCASCADE and Gmsh to create a tetrahedral mesh and plots the voltage.

## Check the current

A drop of 1 V over 0.002 m gives an electric field of 500 V/m. Multiplication by the conductivity gives a current density of **5,000 A/m²** along the positive x axis. The current through the terminal is **5 mA**, so the resistance is **200 Ω**.

The script checks the voltage at every node and the current density in every tetrahedron. It sums `sol.reactions` over the 1 V terminal to measure the supplied current and checks that the net current across both terminals vanishes.
