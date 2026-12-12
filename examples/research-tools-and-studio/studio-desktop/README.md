# Studio figures and workbook editing

Small interactive desktop demo; no solver or native compilation is needed.

## Run in Studio

1. Keep the project folder together and open [`project.pprj`](project.pprj) in [Pentarnion Studio](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.0.0).
2. Open [`main.p`](main.p) and choose **Run File** (F5).

## Project notes

It creates two small vector figures. Use Arrange to split/tab them, Undock to float one, and Tile in Studio for a visual grid. Existing plot data, camera and labels remain attached to each view. Save/Load arrangement stores placement; export saves image/vector results.

Double-click `observations.csv` in the project tree to open its workbook page. Edit a cell or paste a rectangular selection, undo/redo, then use Save or Save As. The data page is separate from the Scripts page and is not executed by Run File. New workbooks can be saved as XLSX. Formulas are stored without recalculation.

Switch View &gt; Interface &gt; Classic/Ribbon. Try F1 on plot3, or search local Help. Copilot remains optional; only explicit Send contacts a configured provider. See ../../docs/STUDIO\_GUI\_GUIDE.txt for limits and detailed desktop controls.

## Supporting files

- [`observations.csv`](observations.csv) · Data table

[Category guide](../README.md) · [All examples](../../README.md) · [Original project notes](README.txt)
