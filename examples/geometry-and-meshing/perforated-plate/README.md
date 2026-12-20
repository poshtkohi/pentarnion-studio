# Planar heat flow around a circular hole

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [perforated-plate.p](perforated-plate.p). Use a build with OpenCASCADE and the Gmsh executable available.

![Planar heat flow around a circular hole](preview.png)

A circular cut-out removes material from a rectangular plate. The script compares the CAD area with the sum of the triangle areas before solving the steady heat equation. The outer edge and the hole wall are both held at zero temperature.

The mesh should become finer around the hole. Compare the two areas after halving the local size in `refine_box`. The linear triangles replace curved arcs by chords, so their total area can differ slightly from the design.
