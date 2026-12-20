# A vascular bifurcation with labelled end faces

A circular inlet divides asymmetrically into two cylindrical branches. The example shows how to find and label the three ports after a Boolean union. The central junction receives a finer tetrahedral mesh.

![Meshed Y-shaped lumen with two different outlet diameters](preview.png)

Open [project.pprj](project.pprj) in Pentarnion Studio with OpenCASCADE and Gmsh available. Select [vascular-bifurcation.p](vascular-bifurcation.p) and choose **Run File**.

## Identify the ports

Each row of `cadgroups(first_grid,"boundary")` describes a patch. The inlet lies in the plane at the bottom of the stem. The left and right caps lie entirely beyond the two separation planes in the script. The second meshing pass assigns these locations fixed labels.

| Label | Location | Default length |
| --- | --- | --- |
| 101 | Inlet | 9 mm |
| 102 | Left outlet | 10 mm |
| 103 | Right outlet | 8 mm |

To check the result, inspect the labels and bounding boxes in the Command Window. If you change a branch angle substantially, check the two separation planes and verify that each picks out one cap.

## Compare geometry and flow

The parameter `left_share` sets the left branch's share of the **cubed inlet radius**. The two daughter radii obey the following construction rule.

```math
r_{\mathrm{in}}^3 = r_{\mathrm L}^3 + r_{\mathrm R}^3.
```

A separate straight-tube estimate assumes steady Poiseuille flow with the same viscosity and pressure drop in both daughters. The estimate for the left fraction is

```math
f_{\mathrm L} = \frac{r_{\mathrm L}^4/L_{\mathrm L}}{r_{\mathrm L}^4/L_{\mathrm L}+r_{\mathrm R}^4/L_{\mathrm R}}.
```

With the default dimensions the left outlet carries about 55.16% of the reference flow. Try increasing its length and observe the decrease in this fraction. The calculation neglects junction losses and local velocity variation. It serves as a reference for a future flow solve.

## Inspect the mesh

The default CAD volume is about 126.59 mm³. Compare it with the summed volume of the tetrahedra and inspect the minimum element quality. Decrease `h` and the local size in `near_fork` together, keeping the local size smaller. Curved walls cause a discrepancy between the two volumes. The script checks the relative difference is below 6% for this demonstration.
