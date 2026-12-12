# Exact symbolic products in an imported nonunital algebra

Work with an imported algebra multiplication table with `import_algebra`.

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open [`nonunital-products-and-scaling.p`](nonunital-products-and-scaling.p) and choose **Run File** (F5).

## Project notes

Open `project.pprj` and run `nonunital-products-and-scaling.p` in a Studio build with the symbolic workflow module. The script uses the exact rational multiplication table provided in `ta6-nonunital.json`.

In this algebra e0\*e0=e1, e1\*e0=e0, e0\*e1=0, and e1\*e1=0. Thus (e0\*e0)\*e0=e0, while e0\*(e0\*e0)=0. The script compares the symbolic components and their numerical values, verifies scalar scaling on both sides, and lowers two ODEs made from these products to checked scalar source.

The final section writes ta6-symbolics-roundtrip.pws in the project folder and reopens it to check that the products and multiplication table survive a workspace round trip. Run the script from a writable copy of the project.

## Supporting files

- [`ta6-nonunital.json`](ta6-nonunital.json) · Data or settings

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
