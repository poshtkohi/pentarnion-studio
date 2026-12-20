# Stress concentration at a circular hole

A circular opening concentrates tensile stress. The script cuts the mesh to one quarter of the specimen and refines the curved arc.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [perforated-plate-stress.p](perforated-plate-stress.p) with **Run File**.

## Interpret the peak

The rollers impose reflection symmetry. A traction of 100 kPa on the 5 m edge produces a total load of 500 kN at unit thickness. The horizontal reaction on the vertical cut should balance it.

Kirsch’s infinite-plate solution gives a peak axial stress three times the far-field traction. Here the edges are a finite distance from the hole, and the peak comes from cell values. The script checks a range of 2 to 4.5 and plots the extension along the line at $y=2$ m against an intact plate. Reduce the last value in `refine_box` and compare the peak again.
