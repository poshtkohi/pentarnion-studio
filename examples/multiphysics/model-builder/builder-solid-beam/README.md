# Deflection of a clamped beam

Open [project.pprj](project.pprj) in Pentarnion Studio and run [builder-solid-beam.p](builder-solid-beam.p) with **Run File**.

Choose **Modelling → Open from Editor** to inspect the declarations. Choose **Solve** to inspect the fields.

Inspect the deformed shape and probe the free tip. Double `load_pa` and solve again. The vertical reaction should double. The script exaggerates displacements by a factor of 300 for the stress plot.
