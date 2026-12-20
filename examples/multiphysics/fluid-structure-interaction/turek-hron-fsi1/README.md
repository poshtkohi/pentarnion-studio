# Turek–Hron FSI1 steady beam

Open [project.pprj](project.pprj) and choose **Run File** on [turek-hron-fsi1.p](turek-hron-fsi1.p).

Water flows around a 0.1 m cylinder and bends a thin elastic beam. The left panel shows the computed speed and the deformed beam. The right panel follows the mismatch in wall displacement during coupling.

## What to check

Compare the four printed quantities with [Hron and Turek, Table 2](https://www.mathematik.tu-dortmund.de/papers/HronTurek2006a.pdf#page=17). The reference tip displacements are 0.0227 and 0.8209 mm at (0.6, 0.2) m. Drag and lift on the **combined cylinder and beam** are 14.295 and 0.7638 N. The interface force alone excludes the cylinder.

The default coarse mesh uses a 7% regression bound on each quantity. Change `level=0` to `1` or `2` to examine spatial resolution. The coupling tolerance controls the interface residual. Spatial discretisation error remains after convergence.
