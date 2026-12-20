# Transport across a nuclear envelope

An off-centre nucleus exchanges a passive tracer with the surrounding cytoplasm. Each point of the nuclear envelope carries a gate whose state depends on concentrations on both sides.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [cell-with-nucleus.p](cell-with-nucleus.p). The first panel displays the open fraction on the envelope. The second compares the two mean concentrations.

## Interpret the model

The geometry is scaled to an outer radius of one model metre. The nucleus has radius 0.45 m and its centre lies at x = −0.18 m. Parameters are illustrative. They have no calibration to a particular cell type.

The cytoplasmic concentration u starts at 1 + 0.5 x, the nuclear concentration v starts at zero and the dimensionless gate g starts at 0.2. Using numerical SI values, the local laws are

```text
dg/dt = 0.5 (u + v) (1 − g) − 0.1 g
J     = 0.3 g (u − v)
```

The gate affects transport through the envelope, and transport changes both concentrations that drive the gate. `mpkinetics` evaluates the gate equation at each local interface node. `mptransfer` applies the flux to the two adjacent volumes with opposite signs.

## Check what is conserved

Only the two concentration fields contain tracer. The script adds their `stored` amounts and checks that this sum stays constant. It separately verifies that the open fraction stays in [0,1], varies across the envelope and increases on average. The curves divide each stored amount by its own meshed volume.

For a controlled gate with an exact reference, see the [selective membrane](../../transport/selective-membrane/README.md). For three separate internal compartments, see the [branched cell](../branched-cell-organelles/README.md).
