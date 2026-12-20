# Gated transfer into a nucleus

Refine the cytoplasm, nucleus and their shared envelope in a single three-dimensional calculation. The measured quantity is the mean concentration in the nucleus after one second.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [adaptive-nuclear-transport.p](adaptive-nuclear-transport.p) and choose **Run File**.

## Connect a surface to two volumes

The cytoplasm contains the initial tracer. A gate $g$ on the nuclear envelope controls the flux from the cytoplasm to the nucleus,

$$
J=0.08g(u-v).
$$

The opening fraction starts at zero. Its exact solution at a surface vertex is

$$
g(x,t)=(0.5+0.4x)(1-e^{-8t}).
$$

The two volume fields have separate node sets. The interface carries its own state variable. Each mesh level solves the original transient with the same reporting times.

## Read the result

The left panel shows the opening fraction on the final envelope. The right panel plots the two mean concentrations. Because the compartments differ in volume, add stored amounts when checking conservation. The script verifies their sum, cancellation of the two interface transfer rates and the analytical gate profile.

This is a scaled numerical example. To study time-step accuracy on a fixed mesh, see [the multiscale cell](../multiscale-cell/README.md).

Related project · [Tracer redistribution in a branched cell](../adaptive-branched-cell/README.md)
