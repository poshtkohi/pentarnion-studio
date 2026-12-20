# Current through a frame with a variable opening

A rectangular cutter passes through a conducting plate. The plate is 3 m by 2 m and 0.5 m thick. Two electrodes maintain a 1 V potential difference across the thickness. The four outer sides and the vertical walls of the opening are electrically insulated.

## Widen the opening

1. Open [project.pprj](project.pprj), select [builder-window.p](builder-window.p) and choose **Modelling → Open from Editor**.
2. Rotate the solid in **Geometry** to see through the opening. The subtraction `caddifference(plate,cutter)` keeps the material outside the cutter. Its tool extends 0.1 m beyond each face to ensure a through-cut.
3. Select `width` in the tree. Change its expression from `1` to `1.5` and choose **Apply**. Both vertical sides of the opening move outwards because its centre stays at x = 1.5 m. Keep the width strictly between 0 and 3 m.
4. Choose **Build Mesh** and check that the opening in **Mesh** is empty. Choose **Solve** and rotate the field in **Results** to inspect the voltage drop along the thickness.

## Check the current

Choose **Run Checks**. The voltage drop is 1 V over 0.5 m. A conductivity of 2 S/m gives a uniform current density of 4 A/m². Multiplying by the remaining conducting area gives the current at the upper electrode.

| Opening width | Conducting area | Outlet current |
| --- | --- | --- |
| 1 m | 5 m² | 20 A |
| 1.5 m | 4.5 m² | 18 A |

The mean potential stays at 0.5 V in both cases. The script also checks the CAD and mesh volumes against the remaining area times the thickness.
