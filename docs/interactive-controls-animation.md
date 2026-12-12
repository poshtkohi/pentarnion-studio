# Interactive Controls and Animation

The optional Interactive Controls and Animation toolbox gives scripts and worksheets the same checked Studio commands for typed controls and figure recordings. Open **Toolboxes → Interactive Controls and Animation** in offline Help, or inspect **Native Modules** in **About Pentarnion Studio**. The module ID is `interactive_controls_animation`. Use `uicapabilities()` to query availability and the current host's player, inline control and export capabilities. AVI, MP4 and PNG use the same Studio frame renderer. MP4 uses the native Windows H.264 encoder when available. Check `uicapabilities().mp4` before selecting it in a script or worksheet.

## First slider

Open `examples/visualization/interactive-controls-animation/project.pprj`. Run `octonion-controls.p` for controls in the figure, or open `octonion-controls.pw` and choose **Run All** for inline controls. The two products in the example have opposite sixth pure-coordinate values at the initial settings. **Product** selects the grouping and **Show other grouping** overlays the second curve. A change to **Samples** takes effect when you choose **Run**.

```p
function void draw_gain(real gain) {
    figure(41);
    plot([0,1],[0,gain]);
}
real gain=1;
figure(41);
record panel=uipanel("gain-study",41,options(placement="auto",persist=true,theme="paper",accent="#147D75",title="Gain study"));
uislider(panel,"gain",gain,options(label="Gain",min=0,max=2,step=0.1,update="release"));
uion(panel,@draw_gain);
uishow(panel);
draw_gain(gain);
```

`uipanel(key,figure_number,options(...))` owns the controls. Give controls stable keys and separate labels. `placement="auto"` chooses a figure panel for a script and inline placement for a worksheet. Use `placement="figure"` to put the controls in the figure from either host.

| Command | Binding and update |
| --- | --- |
| `uislider(panel,key,var,options(...))` | A real or integer variable with ordered `min`, `max` and positive `step`. Integer bounds and step are integral. The slider includes the maximum when the regular step grid misses it. |
| `uicheckbox(panel,key,var,options(...))` | A Boolean variable. Choose `update="change"` or `"run"`. |
| `uidropdown(panel,key,var,choices,options(...))` | Map stable IDs to distinct integer or string payloads in `choices`. Use `labels=options(...)` to give the IDs display text. |
| `uibutton(panel,key,options(...))` | An action, or `role="run"` to apply staged values. An optional integer variable before the options receives the click count. |
| `uion(panel,@handler)` | The default checked void function. Its parameters use control keys as their names and the corresponding Studio types. Use `uion(panel,key,@handler)` for an override. |
| `uishow(panel)`, `uirun(panel)`, `uiclose(panel)` | Activate, execute the panel's Run action, or close the panel. |

A drag slider can publish while you move it. A release slider changes the applied value when you finish the gesture. A Run slider keeps the proposed value pending. **Run** commits the staged values together. A handler receives the accepted values as typed function arguments. Choose **Stop** to cancel a long calculation at its next cancellation point.

Save the worksheet after changing settings. A compatible inline panel shows its saved applied and pending values when you reopen it. The first control action rebuilds the checked setup through `uishow` and runs the requested callback. Opening the worksheet displays the saved figure and runs no calculations. Choose **Run** to apply pending settings. If the setup requires operations such as an import, file export or background job, use **Run to Cursor** once to rebuild its live workspace.

## Choose a panel theme

Set `theme` in `uipanel` options. `studio` follows the desktop palette. `paper` provides a light palette and `graphite` provides a dark palette. Use `accent="#147D75"` to choose a panel accent. `title` sets the displayed heading and leaves the panel key available for matching saved settings. The options work for both figure and inline worksheet panels.

The worksheet saves the panel theme, the pending values and a figure preview. With the vector plot module, the recorded preview preserves the figure's typography and subplot arrangement. A plot saved with the earlier bitmap renderer gains the styled preview after the next successful plot update and save.

## Capture a changing figure

Open `wave-movie.p` or `wave-movie.pw` in the same example project. Each of its 24 captures contains the 3D surface, its camera and the corresponding centre-line trace. The example previews in the desktop and makes file export explicit through `save_files`. For headless execution use `penta-run --headless-figures`.

| Command | Use |
| --- | --- |
| `moviecreate(figure_number,options(fps=24,max_frames=...,max_bytes=...))` | Create a bounded recording for the target figure. |
| `moviecapture(clip)` | Capture one complete figure after drawing and camera changes. Returns a one-based index. |
| `movieinfo(clip)` | Inspect frame count, current position, frame rate and duration. |
| `figcamera(figure_number,subplot_index,options(azimuth=...,elevation=...))` | Set the view angles in degrees. |
| `movieplay(clip)`, `moviepause(clip)`, `movieseek(clip,n)` | Play, pause and seek in the desktop preview. |
| `movieexport(clip,destination,options(format="avi",width=640,height=360,fps=12))` | Write the captured frames in order. Use `format="mp4"` with an `.mp4` filename and even pixel dimensions for H.264 video. Use `format="png"` for numbered images and a manifest. |
| `movieclose(clip)` | Release the recording. |

Call `plotstyle` on each subplot to set the figure fonts, line widths and legend options before capturing it. The wave example uses the same serif style in both panels and supplies mathematical axis labels. The styled renderer uses Studio mathematical fonts when the vector plot module is available. Use the same frame dimensions when comparing preview and exports. Resizing a frame reflows the subplot layout.

Frame 1 has display time zero. At 12 fps, 24 frames play for two seconds. Export at 24 fps to play the same frames in one second. Display timing is independent of the time coordinate used in the calculation. AVI stores uncompressed frames, so resolution and frame count determine the file size.

## Play a saved 3D trajectory

Open `examples/published-studies/PentarnionGravity500/project.pprj`, select `TwoBody.p` or `ThreeBody.p`, and press F5. The scripts integrate to model time 500, then open one continuous 500-second movie at 12 fps. Use the figure's **Playback length (seconds)** control and **Open movie at this duration** to replay the same solved samples at a new speed.

```p
record film=moviecreate(32,options(times=timestamps,tracks=positions,
    reference_tracks=reference,fps=12,duration_seconds=500,trail_time=8.5));
movieplay(film);
```

Set up a figure with a single 3D subplot before creating the movie. The movie uses its labels, camera, axis limits, and body colours. `times` is a finite, strictly increasing vector. `tracks` has one row per time and three consecutive (x,y,z) columns per body. Optional `reference_tracks` has the same body columns and at least two rows of its own. Reference paths remain visible throughout playback. Each body has a marker, a pale history, and a bright trail that covers the last `trail_time` units of model time. The marker and both trail endpoints interpolate between the actual sample times.

The player keeps the requested duration. Its logical frame count rounds `duration_seconds * fps` to the nearest whole frame, with a minimum of two and a maximum of 1,000,000. The first and last displayed frames show the first and last saved positions. `movieinfo` reports `display_time` as the start of the selected frame, so the last frame of the 500-second example starts at approximately 499.92 seconds. Play, pause, and scrub preview frames on demand. The player may skip intermediate frames if rendering is slower than the display rate.

`uicapabilities().trajectory_movies` reports availability of sampled movies. Check `player` for desktop preview. The export tools stream generated frames under their existing time and file-size budgets. Captured figure clips use `moviecapture` and its 240-frame limit.

Saved PDE fields use the existing `animatefield`, `animationframe`, `playanimation`, `exportframes` and `exportvideo` commands. Those field commands continue to work in builds with the optional toolbox disabled.
