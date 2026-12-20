# Mesh motion in a piston chamber

Open [project.pprj](project.pprj) in Pentarnion Studio, select [moving-piston.p](moving-piston.p) and choose **Run File**.

The top edge moves down at 0.25 m/s. Nodes on the side walls slide with it. A Laplace solve extends the imposed boundary motion to the interior of the mesh.

The chamber has width 2 m and depth 1 m. Its volume is $V(t)=2-0.5t$ in cubic metres. The script compares the mesh integral at every saved time with this expression. At 1 s the minimum relative Jacobian is 0.75 and the volume is 1.5 m³.

The figure pairs the final mesh with the volume history. The geometric conservation error compares each cell's volume change with the swept volume over the last time step. This example prescribes motion and solves no fluid equations.
