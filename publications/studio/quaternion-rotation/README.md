# Quaternion rotation

Open `quaternion-rotation.pprj` in Pentarnion Studio and run `quaternion-rotation.p`. With the Studio command-line tools on your path, the equivalent commands from this folder are

```text
penta-check quaternion-rotation.p
penta-run --headless-figures quaternion-rotation.p
```

The script writes `rotation-samples.csv` and the vector figure `quaternion-rotation.pdf` alongside the source. Each of the 241 rows contains the angle in radians and the scalar, $i$, $j$ and $k$ coefficients of the rotated unit vector. Angles increase about the positive $k$-axis. The arrows in the left panel show the initial direction and the positive quarter turn. The right panel shows the three vector coefficients over one revolution.
