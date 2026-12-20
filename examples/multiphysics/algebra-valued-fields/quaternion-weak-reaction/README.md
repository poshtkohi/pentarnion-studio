# Ordered quaternion reaction on a sheet

Open [project.pprj](project.pprj) in Pentarnion Studio and run [quaternion-weak-reaction.p](quaternion-weak-reaction.p) with **Run File**.

## Why order matters

The Hamilton product gives $ij=k$ and $ji=-k$. The solution of $q'=iq$ on the unit square is $(1+x)(j\cos t+k\sin t)$. The left panel shows the final coefficient of $k$. Its spatial integral follows $1.5\sin t$ in continuous time.

## What the script checks

`mpweakproduct` reads the multiplication table of `H`. Each list follows the same declared basis order. Four algebraic rows fix the left factor and four evolution rows advance the field. Ten backward Euler steps of length 0.1 damp the rotation slightly. The assertions check both final integrals against the discrete rotation and compare the coupled Jacobian with independent perturbations.

To experiment, swap the two input lists in `mpweakproduct`. The sign check should fail because the field now rotates the other way.
