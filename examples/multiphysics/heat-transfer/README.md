[Multiphysics Modelling](../README.md) / Heat transfer

# Heat transfer

Predict a temperature profile, then examine how contacts, material properties and cooling change it.

Open `project.pprj` in the chosen folder, select the script and choose **Run File**. The project guide gives the assumptions and the numerical checks.

| Project | What to check |
| --- | --- |
| [Heat flow through a two-layer slab](multilayer-slab/) | 310 K at the joint and 0.08 W through both layers. |
| [Temperature jump across a thermal contact](thermal-contact/) | Two temperatures of 320 K and 305 K, with 0.06 W transferred. |
| [Heat through a composite wall with convective cooling](composite-heat-transfer/) | Check temperatures of 335, 330 and 310 K and a 20 W heat rate. |
| [Temperature in a composite sphere](composite-thermal-sphere/) | Compare the computed centre and contact jump with the spherical solution of 307 K and 2 K. |
| [Anisotropic heat conduction in a plate](anisotropic-conduction/) | Rotate the heat flux with a symmetric tensor. |
| [Heating with tabulated thermal conductivity](tabulated-conductivity/) | Evaluate conductivity and its temperature derivative. |
| [Transient heat diffusion in an insulated plate](transient-heat/) | A 20 K temperature mode decays to about 7.45 K amplitude in one second. |
| [Adaptive heat transfer in a cooling strip](adaptive-heat-transfer/) | Compare the temperature with 300 + 8x exp(−3t) at the requested times. |
