# Bending of a heated bimetallic strip

Which way does a heated strip bend? The upper layer expands more, so it occupies the longer outside of the bend. The tip moves down.

Open [project.pprj](project.pprj) in Pentarnion Studio and run [bimetallic-strip.p](bimetallic-strip.p) with **Run File**.

## Compare the curvature

Both layers are 0.5 m thick and have the same Young’s modulus. The two thermal expansion coefficients follow the order of the material assignments. A 100 K increase gives a free strain mismatch of 0.001. For this symmetric section beam theory predicts a curvature magnitude of $1.5\times10^{-3}$ per metre and a tip displacement of −48 mm.

The script allows a 15% difference because the clamped end is a 2D constraint. The left panel enlarges motion 20 times and uses independent horizontal and vertical scales. The right panel compares linear and quadratic displacement on the same mesh. Swap the coefficients to reverse the bend and reverse the sign in the beam estimate before repeating the check.

## Export a one-second MP4

On a system with MP4 support, set `export_mp4=true` to write `bimetallic-strip.mp4` beside the script. A repeat export replaces that file. The ten frames scale the displacement from 10% to 100% of the enlarged final shape, with the colour field held at its final value. This illustrates proportional loading in a linear model. Playback time has no physical time scale.
