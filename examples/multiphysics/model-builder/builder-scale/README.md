# Scale a solid

A conducting pad has square electrodes on its upper and lower faces. The lower electrode is held at 1 V and the upper one at 0 V. The material has conductivity 2 S/m. The side walls are insulated.

## Enlarge the pad

1. Open [project.pprj](project.pprj), select [builder-scale.p](builder-scale.p) and choose **Modelling → Open from Editor**.
2. Choose **Run Checks** and read the initial current in **Study log**.
3. In **Geometry**, select `pad`, choose **Scale** and set **Snap** to **0.1×**. Drag a square handle outwards to a factor of 1.5. All three dimensions change together.
4. Choose **Build Mesh** and inspect the upper and lower faces. The mesh size is one quarter of the current thickness. The script places both electrodes using the new bounds.
5. Choose **Run Checks** again. In **Results**, compare the potential range with the original 1 V drop.

## Predict the current

The current equals conductivity times electrode area times voltage drop divided by thickness. Scaling each length by a factor of 1.5 increases area by a factor of 2.25 and thickness by a factor of 1.5. The resulting current increases by a factor of 1.5.

| Scale factor | Electrode area | Thickness | Current |
| --- | --- | --- | --- |
| 1 | 1 m² | 0.5 m | 4 A |
| 1.5 | 2.25 m² | 0.75 m | 6 A |

The script checks the upper electrode current, mesh volume and mean potential. Keep the electrodes perpendicular to Z for this study. Tilting the pad would require different boundary selections.
