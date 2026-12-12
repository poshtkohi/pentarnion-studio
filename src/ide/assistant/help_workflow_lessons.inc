 {"PENTA-home","Pentarnion Studio","Built-in overview",QStringLiteral(R"HELP(
Find a workflow in Contents, or search for a command such as `odesolve`, a task such as “terminal events”, or an example name. Press F1 on a name in a script or worksheet to open its Help.

- [Command Window and scripts](penta-help://topic/PENTA-command) explains how to run a project, read diagnostics and work in a worksheet.
- [Core Programming](penta-help://topic/PENTA-core-programming) covers language features, data structures, classes, files and serialization.
- [Figures and subplots](penta-help://topic/PENTA-figures) shows how to build and export a figure that can be regenerated from a script.

Toolboxes contains task-based guides with runnable examples and expected results. Use Examples to browse projects by subject and Command Reference to look up argument syntax.
)HELP")},
 {"PENTA-command","Command Window and scripts","Studio workflow · Project, script and worksheet",QStringLiteral(R"HELP(
Work in a saved .p script for a calculation you want to rerun. Use a .pw worksheet for a calculation with narrative, symbolic results or plots alongside the code. Use the Command Window for small commands and inspecting values from the current workspace.

## Run A Script

1. Open a project from Home, or create a project of your own. The Project pane lists its script and worksheet files.
2. Open or create a script, then choose Run File (F5). A saved script can also be run with `run("filename.p")` from the Command Window. Relative file paths follow the execution context, so keep input files with the project or give an explicit path.
3. Read the Command Window for results. For a diagnostic with a file and line, open that location and correct the first reported error. Run again after editing.

This script calculates the mean of four measurements and prints 5.0. Change one of the numbers to check how the result depends on the input.

```p
matrix measurements = [1.0, 3.0, 7.0, 9.0];
matrix total = sum(measurements(:));
real average = total(1)/numel(measurements);
display("Mean measurement", average);
assert(abs(average - 5.0) < 1e-12);
```

## Run Worksheet Groups

Use a narrative group to explain the model and code groups to declare inputs, execute the calculation and inspect results. Run the setup group before a group that reads its values. Run to Cursor replays the preceding groups to recreate the inputs for the selected result. For symbolic output, see [Symbolic Computing](penta-help://topic/PENTA-symbolic).

## Inspect or Interrupt A Run

- `whos` reports workspace names, types and shapes. Use `display(value)` for the content you want to see. `clc` clears the transcript, `clear` clears workspace variables, and `close("all")` closes the current figures.
- A foreground program can wait at `input(prompt)` for a number or at `input(prompt,"s")` for text. Reply in the Command Window and press Enter. Ctrl+C interrupts a waiting or running calculation.
- If a worksheet reports an unknown name, check the spelling and run the group that declares it. If a script cannot read a file, check its project-relative path and use `fs.exists` to inspect the actual input location.

Try examples/core-programming/first-project and examples/core-programming/command-window-input. See [Core Programming](penta-help://topic/PENTA-core-programming) for typed declarations, loops, functions and exception handling.
)HELP")},
 {"PENTA-figures","Figures and subplots","Core Programming · Plotting and export",QStringLiteral(R"HELP(
Create reproducible figures from the same script or worksheet that computes the data. Use `figure` to choose the figure, `subplot` to choose a panel, and `plot`, `plot3`, `mesh`, `surf` or `imagesc` for the data view.

## Plot A Signal and Its Residual

The upper panel will show a sine wave and an approximation on the same axes. The lower panel will show the measured difference, using the same time coordinates. The script also exports an SVG in the current project or script directory.

```p
matrix t = linspace(0.0, 6.0, 241);
matrix observed = sin(t);
matrix fitted = 0.96*sin(t+0.05);
figure(1, "Name", "Signal and residual", "NumberTitle", "off");
subplot(2,1,1);
plot(t, observed);
hold("on");
plot(t, fitted);
hold("off");
title("Observed signal and fit");
ylabel("Signal");
legend("Observed", "Fitted", options(location="northwest", box=1));
grid("on");
subplot(2,1,2);
plot(t, observed-fitted);
title("Fit residual");
xlabel("Time"); ylabel("Observed minus fitted");
linkaxes([1,2], "x");
exportgraphics("help-signal-and-residual.svg",
    options(width_cm=16.0, height_cm=12.0, overwrite=1));
```

## Understand The Layout

- `subplot(2,1,1)` selects the top panel in a two-row layout. Labels and legends apply to the selected panel. `hold("on")` overlays the next curve there, and `hold("off")` restores ordinary replacement for later plotting.
- `linkaxes([1,2],"x")` keeps the time axes aligned when you zoom or pan. Adjust the legend using its location option. Use `plotstyle` for consistent font, line and colour settings across panels.
- A data tip reports sampled coordinates. Use a more finely sampled model or, for an ODE, `deval` if you need to show rapid variation between stored outputs. See [Inspect, Interpolate and Plot A Solution](penta-help://topic/PENTA-ode-output).

## Export A Whole Figure or One Panel

Use Export Image in the Figures pane for a manual export. Use `exportgraphics` for a repeatable file with figure size and format controlled by the script. Specify `subplot=2` to export only the second panel. The example opts into replacing the named SVG on subsequent runs.

For artwork with sharp lines and text, use a vector format such as SVG or PDF with the Studio renderer. For PNG set the output size and `dpi`. Increase plot font sizes or simplify labels when the exported panel will be printed small.

If only one of several lines appears, check the active subplot and the hold setting. If the file did not appear where expected, check the project-relative path and overwrite option. See examples/visualization/publication-plots for linked axes, 3D grids and exports, and [Interactive Controls and Animation](penta-help://topic/PENTA-interactive-controls-animation) to vary plots and export recordings.
)HELP")},
