# Electrothermal feedback in a conducting block

A 4 V supply drives current through a 2 m long conductor with a 1 m² cross-section. Its electrical conductivity decreases as it heats. Current produces heat through `joule_heating`, and the native function `sigma_law(T)` feeds temperature back into the electrical equation. The `temperature_feedback` declaration checks this dependency.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [electrothermal-feedback.p](electrothermal-feedback.p). OpenCASCADE and Gmsh generate the tetrahedral mesh. Both terminal faces stay at 300 K. The other faces are electrically and thermally insulated. Thermal conductivity is 1 W/(m·K).

## Predict the current and peak temperature

The electrical conductivity in S/m is **1 / (1 + 0.01(T − 300))**, with T in kelvin. At 300 K the block would draw 2 A and consume 8 W. Heating raises the resistance and reduces the current.

The uniform cross-section and insulated sides give a one-dimensional reference. Use numerical SI values and write r = 1 + 0.01(T − 300). For current I, the current density has the same numerical value because the cross-section is 1 m². The heat source is I²r. The heat equation becomes r″ + 0.01 I²r = 0 with r = 1 at both ends.

```text
r(x) = cos(0.1 I (x − 1)) / cos(0.1 I)
Voltage drop = I × integral of r from 0 to 2 = 20 tan(0.1 I)
```

Setting the drop to 4 V gives **I ≈ 1.973956 A** and **power ≈ 7.895822 W**. The midpoint reaches **300 + 100(√1.04 − 1) ≈ 301.9804 K**.

## Compare the numerical solutions

The fully coupled study updates voltage and temperature together. Each segregated sweep updates voltage first and temperature second. Both start with 2 V and 300 K in the interior. The script checks the maximum differences between the two voltage and temperature fields.

The electrical terminal power, integrated Joule heating and extracted heat should agree on the same mesh. The comparison with the continuous solution also depends on mesh resolution. Try target edge lengths of 0.4 m, 0.2 m and the supplied 0.15 m. Compare each current and peak temperature with the reference values. The maximum over mesh nodes may change unevenly with refinement.
