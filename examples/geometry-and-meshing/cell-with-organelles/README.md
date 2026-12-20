# A cell with seven internal compartments

A spherical cell encloses a nucleus, three rod-shaped organelles and three small vesicles. The surrounding cytosol is the eighth material region. All dimensions are illustrative and measured in micrometres.

![Nucleus, three elongated organelles and three vesicles inside an equatorial guide ring](preview.png)

Open [project.pprj](project.pprj) in Pentarnion Studio with OpenCASCADE and Gmsh. Select [cell-with-organelles.p](cell-with-organelles.p) and choose **Run File**.

## Interpret the view

The large off-centre sphere is the nucleus. Three capsules represent the elongated organelles and the three smaller spheres represent vesicles. A thin ring marks the cell equator. The script hides the exterior of the cell to reveal the seven inclusions. Only the display geometry contains the ring.

## Verify the compartments

The capsule helper joins two hemispherical caps to the ends of a cylinder. The cylinder length is measured between their centres. With cap radius $r$ and cylinder length $L$, its volume is

```math
V = \pi r^2 L + \frac{4\pi}{3}r^3.
```

The script compares the sum of the analytic volumes with the CAD volume of the inclusions. A single `cadfragment` call partitions the original cell. The total volume stays fixed and each shared internal wall contributes once to the area. With the default dimensions, the nucleus occupies about **3.78%** of the cell volume and the cytosol about **94.81%**.

## Inspect the volume mesh

The record `grid` contains the complete tetrahedral mesh. The refinement box near the equator resolves the small vesicles more finely than the cell wall. Use `display(groups);` to inspect each region's tag, cell count and bounds, and `cadgroups(grid,"interface")` for shared surfaces. The script checks for eight regions, positive element quality, nonempty interfaces and an overall volume difference below 3%.

Try decreasing the last entry of `refine_box`. Inspect the number of cells inside each vesicle. A small discrepancy in total volume can hide local errors in tiny compartments. This example studies geometry and discretisation. Compartment transport rates and membrane kinetics remain unspecified.
