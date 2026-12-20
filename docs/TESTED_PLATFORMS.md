# Tested platforms

## Studio 1.1.0 for Windows x64

The unsigned installer was checked on Windows 11 x64 under a non-administrator account. The staged scientific runtime passed 377 checks. These included 182 static checks and 182 runs across 172 projects, plus 13 package checks. The installed application passed 50 checks and the installer passed 43 lifecycle checks. The inventory matched 31,264 files. Python 3.12 and MATLAB R2020a were tested separately for exports.

A catalogue limitation remains for the animation toolbox. Use `module_info("interactive_controls_animation")` to check availability. Accessing the same field on an assigned catalogue record can raise E1204.

The lifecycle checks covered a fresh installation, reinstallation of the same build, recovery, preservation of an edited example and uninstall. Directory junctions were tested. The account lacked permission for the file symlink fixture. Migration from a different version, Windows 10, a full Linux desktop build and online provider downloads were outside this run. At 200% scaling on a very small screen, parts of About can be clipped.

## Earlier builds

Keep preparation checks, historical development checks and new release validation
separate. A successful configure is not a successful build; a headless numerical
test is not a desktop interaction test.

| Platform | Evidence | Limits |
| --- | --- | --- |
| Windows 11 x64, host build 26300, GCC 16.2 UCRT64 | The Studio 1.0 Windows host passed the Help layout tests, and its scientific distribution passed installation, update, uninstall and 75 installed workflow checks. | See the v1.0.0 release notes for validation of the public installer. |
| Windows 11 x64, host build 26300, GCC 16.2 UCRT64 | The 31 October 2026 standalone preview installer passed 43 installed lifecycle checks and 62 installed workflow checks (105 total). Workflows included native ODE, roots/optimisation/derivatives, algebra arrays, real FD/FEM PDEs, matrix operations, CSV/XLSX and image export. | Evidence belongs to that frozen preview build; it does not automatically validate a new source build. No desktop resize/maximise stress testing. |
| Windows 10 x64, version 1903/build 18362 or later | Intended installer target. | A clean Windows 10 VM run is pending. |
| Ubuntu 24.04.5, GCC 13.3, Qt 6.4.2 | An earlier development snapshot recorded 169 passing tests and one skipped test. | Historical result only. The current GUI and new public packaging have not been validated on Linux. |
| macOS, Windows ARM, other Linux distributions | No current release validation recorded. | Not advertised as tested. |

The current public-source preparation results are recorded separately in
`docs/PREPARATION_RESULTS.md`. CI configuration is supplied, but a workflow file
is not evidence that hosted CI has run. Optional MATLAB/MEX validation requires a
separately licensed external MATLAB installation; MATLAB is not bundled.

The standalone preview was unsigned. It has no SignPath Foundation approval.
CLI and GUI equation typography can differ. File-symlink adversarial testing was
not available on the preparation host; directory-junction tests were performed.

For release validation use one build/test worker initially and keep GUI checks
bounded and offscreen. Do not run continuous window resizing, maximise loops or
graphics stress tests on a contributor's desktop.
