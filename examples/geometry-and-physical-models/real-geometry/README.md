# Real geometry and five-coordinate surfaces

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).
2. Open the script you want to try and choose **Run File** (F5).

## Included examples

| Script | What it demonstrates |
| --- | --- |
| [`primitives-and-intersections.p`](primitives-and-intersections.p) | Native triangle meshes retain real coordinates, faces and boundary tags. |
| [`parametric-surface-in-five-coordinates.p`](parametric-surface-in-five-coordinates.p) | A genuine two-dimensional surface embedded in all five coefficient axes. |

## Project notes

Run `primitives-and-intersections.p` for analytic primitives, real intersections and native mesh plots. Run `parametric-surface-in-five-coordinates.p` to retain and inspect every coefficient of a Pentarnion-valued parameterization.

Mesh records hold vertices (N by dimension), one-based triangular faces, boundary edge rows \[vertex1,vertex2,tag\], coordinate kind and algebra context. The induced Euclidean surface metric is used for geometric measurements. meshplane assigns left/right/bottom/top tags1/2/3/4. Open cylinder ends use1/2. paramesh derives boundary tag1; periodic axes require samples without a duplicated endpoint. Transforms retain all2..5 resulting real coordinates.

meshinfo provides area, polygonal curve length, orientation/manifold checks, quality measures, face areas and normal projectors. Unique unit normals and signed enclosed volume are available only where dimension/topology allow them: three coordinates, and a closed consistently oriented surface for volume. Manifold/degeneracy checks do not prove global non-self-intersection.

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
