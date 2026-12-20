# An involute spur gear with a drilled web

The script constructs an 18-tooth spur gear from a repeated tooth profile. A centre bore and six circular holes remove material before the profile is extruded to a thickness of 6 mm.

![18-tooth spur gear with a drilled web](preview.png)

Open [project.pprj](project.pprj) and choose **Run File** on [mechanical-gear.p](mechanical-gear.p). The project uses OpenCASCADE and Gmsh.

## Construct a tooth

The default module of 2 mm gives a pitch radius of 18 mm. For pressure angle $\alpha=20^\circ$, the base circle has radius $r_b=18\cos\alpha$ mm. At each radius $r$ from the base to the tip, compute the rolling parameter $t=\sqrt{(r/r_b)^2-1}$. The involute turns through $t-\arctan(t)$ radians.

The script mirrors that flank, connects the base circle to the root by radial segments and uses short chords across the lands. All teeth share one closed perimeter. The root transitions are simplified and omit cutter-generated fillets. This is a meshing demonstration for a sampled gear profile.

## Check the result

The script accumulates the polygon area by the shoelace formula. Subtracting the seven circular areas and multiplying by the thickness predicts a volume of **4,839.71 mm³**. The CAD volume should agree. Straight chords across the holes remove slightly less material in the mesh.

## Try one change

Increase `samples` from 4 to 5. The sampled flank changes and the CAD volume increases to about **4,842.19 mm³**. Then hold `samples` fixed and reduce `h` to explore the separate effect of mesh resolution. The [meshing guide](../../../docs/geometry-and-meshing.md) explains how to inspect element quality.
