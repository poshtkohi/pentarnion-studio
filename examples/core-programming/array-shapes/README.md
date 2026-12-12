# Arrays, masks and grids

Reshape arrays, build coordinate grids, and use a logical mask to select or replace samples. The project also compares two common grid conventions and checks a reshape round trip.

## Run in Studio

Open [project.pprj](project.pprj), then run [main.p](main.p). The Command Window reports each calculation. Figure 1 compares the original samples with the masked assignment.

| Operation | Expected result |
| --- | --- |
| Reshape `[1,2,3;4,5,6]` to three rows and two columns | `[1,5;4,3;2,6]` |
| Extract the samples above 4 | `[5,8,9]` at one-based indices `[2;4;6]` |
| Set those samples to 4 | `[2,4,1,4,3,4]` |
| Compute the dot product of `[1,2,3]` and `[4;5;6]` | `32` |
| Compute the Euclidean norm of `[3,4]` | `5` |

Compare `meshgrid` with `ndgrid` to see how each arranges the same coordinate vectors. Reshape follows column-major order, and assigning through a mask leaves earlier array values unchanged.

[Core Programming examples](../README.md)
