# Nonlocal feedback between separated regions

Open [project.pprj](project.pprj) in Pentarnion Studio and run [nonlocal-feedback.p](nonlocal-feedback.p).

A sample and a controller occupy two separate unit squares. The controller responds to a single number, the spatial average of the sample. A second signal feeds its own average back to the sample three times as quickly. The two regions have different meshes and no physical contact.

## Why there are two links

Each `mode="mean"` link measures the source region and drives the target towards that measurement. It has no automatic return term. Removing the second link makes the coupling one-way and changes the invariant checked below.

## Read the panels

A source proportional to the horizontal distance from the sample centre adds as much as it removes. The left panel therefore shows a persistent gradient even when the means in the right panel almost coincide.

For the two unit volumes the means $U$ and $V$ obey $U'=3(V-U)$ and $V'=U-V$. Hence $U+3V=1$ for all times and the common equilibrium is 0.25. The script checks that weighted sum at every saved time. It also checks that the field remains spatially nonuniform.
