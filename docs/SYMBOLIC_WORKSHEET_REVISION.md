# Symbolic worksheet revision

This records the changes in the local Windows development build. The reference
for use and build options is [Advanced symbolic computation](ADVANCED_SYMBOLIC_SUPPORT.md).

## Worksheet review

| Item | Implementation and evidence |
| --- | --- |
| R01 | Restrict the absolute-value square rewrite to the real domain. The language fixture checks the complex expression with value 2 and the real expression at a negative argument. |
| R02 | Collect restrictions and approximation before multiplication can discard an operand. Quoted and typed expressions share named symbol metadata. Fixtures check rejected poles and nonpositive logarithm points after simplification to zero. |
| R03 | Keep forward, inverse, and pullback domains in their own coordinate spaces. Compose charts by substitution and transport the Gram matrix. Native chart tests check composed and inverse-specific restrictions. |
| R04 | Substitute the candidate into the model's restrictions and retain time-domain conditions with residual status. A runtime probe retains the hole at the excluded time even when the residual is zero. |
| R05 | Preserve the original ordered basis, existing chart conventions, moving term, exact Gram treatment, and parameter dependencies. Native and runtime chart regressions cover the supported coordinate examples. |
| R06 | Install bounded, compiled root callbacks for supported numerical guards, alongside initial and sample checks. A crossing between requested samples is detected at time 1. A nonnegative guard admits a trajectory starting at the boundary and moving inward. |
| R07 | Fence compound graphical leaves in precedence-sensitive positions. Native source generation and visual tests cover powers and both ordered product shapes. |
| R08 | Append each successful worksheet invocation with source, import snapshots, context, and RNG. Archive tests replay a two-cell dependency and check deliberate reruns, failures, cancellation, and capture limits. |
| R09 | Commit PNG and other supported figure exports in worker order after source and import revision approval. Templates follow existing overwrite rules. A failed export diagnoses the source statement and leaves already completed external writes in place. Place a read of a newly exported template in a subsequent worksheet group. |
| R10 | Retain a bounded ordered tree with algebra identity, symbols, and derived components. The paired example compares all six bracketed terms against a direct numerical contraction and checks a second algebra. Cross-expression DAG interning and expansion memoization are still open. |
| R11 | Typed, quoted and advanced operations share the scalar core where they use compatible graphs. The native-source adapter reuses its canonical representation. Legacy `cas*` and science symbolic implementations remain separate. |
| R12 | Keep an independent live figure scene across successful worksheet groups. Historical groups share immutable figure history and open at most three interactive viewers at once. Closing a historical viewer leaves the live scene intact. |
| R13 | Save inert text, math and the active figure's bounded PNG preview, including its subplot layout. Older .pw files load. Malformed optional recordings are recoverable, and opening saved results never executes user code or recreates exports. A preview has no editable plot data. |
| R14 | Typeset document mathematics with its own budget. Wide rows and matrices use horizontal scrolling at a readable size, retaining full LaTeX, text, and source. Very large outputs can exceed the supported renderer and use the full-text fallback. Full virtual pagination remains open. |
| R15 | Add dimension-aware graphical grids, row and column editing, bounded validation and legacy-shape migration. The core GUI checks compare 5×1 and 5×5 projections, insertion and removal, input focus, and invalid shapes. |
| R16 | Add the operation catalogue, update built-in Help and specifications, and distinguish exact identities, conditional results, numerical observations, and unresolved evidence. |
| R17 | The [ordered chart study](../examples/geometry-and-physical-models/symbolic-ordered-chart-study) includes a dense bracketed field and Jacobian, a separate known radial solution, a mapped trajectory residual, a native integration, cross-group plots, an export and a fresh archive replay. |

Archived invocation history describes successful executions. A worksheet's saved
display records what was visible after an earlier execution and does not populate
the current workspace. Save the worksheet to write the recording. Opening it,
inspecting the display, or saving the source does not run a solver. Recompute
after a relevant edit to update the displayed provenance. Run All resets the
live worksheet session. Explicit replay may write into its isolated output
directory.

## Advanced stages 5–16

Each stage has an implemented path. The tasks below remain broader than the
current coverage, so the table does not sign off any entire stage.

| Stage | Implemented path | Remaining scope |
| --- | --- | --- |
| 5 | Native FLINT adapter. | For current operation coverage, see [Advanced symbolic computation](ADVANCED_SYMBOLIC_SUPPORT.md). |
| 6 | Exact rational polynomial and ideal operations, real isolation, saturation and selected reduction witnesses. | Full algebraic coefficient domains and every required certificate path. |
| 7 | Exact scalar matrices through the provider, FLINT rational determinant, selected left and right algebra operators. | Complete exact algebra-operator families, all parameter branches and research-scale acceptance cases. |
| 8 | Bounded exact or conditional equation and inequality results, root objects, generic and scalar parameter branches. | General multivariate branch coverage and algebra-valued solving. |
| 9 | Selected integrals, limits, series, sums, products and integral transforms, with conditions and residual evidence where available. | Remaining requested cases across branches and functions. |
| 10 | Jacobi real evaluations and symbolic argument derivatives, selected provider special functions, high-precision points, and a rigorous real square-root enclosure. | Weierstrass and broader Arb/ACB enclosure families. |
| 11 | Typed directional and mixed second derivatives with ordered algebra products, and selected operator forms. | Full operator and derivative contract, including remaining adjoint conventions. |
| 12 | Selected scalar ODE, first-order scalar PDE and recurrence answers, and an independently checked constant-linear flow. | Full series/solution coverage, singular cases and requested PDE cases. |
| 13 | Exact chart and Gram operations, selected alternating forms and variational residuals. | Remaining covariant tensor, geometry and constrained mechanics requirements. |
| 14 | Exact bounded rational algebra structure spaces, kernels and loci equations. | Complete polynomial map exploration, decomposition, and all table families. |
| 15 | Exact bounded first-integral searches, candidate verification, ideal preservation and Darboux checks. | General invariant discovery, remaining research-scale examples and optional proof-assistant integration. |
| 16 | Local builds, optional modules, native code lowering for the supported real ODE subset, and paired examples. | Full backend lowering/export coverage and release-platform validation. |

## Validation executed

The Windows UCRT64 CMake/Ninja build produced the local Studio and CLI.
The focused CTest run passed all 21 suites, including the legacy CAS,
universal algebra persistence, the advanced provider, native PNG and
template export, archives, command window, and offscreen worksheet, Help
and Copilot checks.
The worksheet's direct Qt test run reported 18 passes including setup and
cleanup. Its visual checks inspect typeset pixmaps and scrollbar behaviour
instead of opening a physical desktop window.

The pinned offline provider passed 12 Python protocol and mathematics
tests. The Advanced Studio language suite also passed with the Python
path deliberately unavailable. FLINT determinant and Arb ball checks ran
with the pinned Windows SDK. A separate feature-off CMake configuration
generated no symbolic workflow module and set the CLI worksheet flag to
disabled. Linux and clean-machine packaging are unverified.

Both ordered chart examples ran with `penta-run --headless-figures`,
produced identical PNG bytes, and replayed from separate scratch
directories. The original commutator and coordinate experiment `.p` and
`.pw` examples ran successfully. A separate saved-workspace probe retained
the strings `((c)*(p))*(p)` and `(c)*((p)*(p))` across an inert workspace
reload. The chart probe's generated native code used real division for
the reciprocal of an exponential, and the model carried no obsolete
intermediate coordinate into the parameter list.

## Graphical numerical evaluation

The local Windows build and CLI were rebuilt with CMake and Ninja in
`build/windows-release`. All seven focused CTest suites passed, covering
the symbolic core and language, advanced provider, typed symbolic
language, offscreen worksheet and Help, and Command Window. A graphical
test verifies exact fractions, decimal inputs, typed `evalf`, and a
single typeset approximation below the exact result. The saved row
reopens without running the worksheet. CLI checks verified that
`evalf(1/x,options(x=4))` yields 0.25 and that missing bindings or an
excluded binding produce a diagnostic. Linux and native desktop
validation were outside this test run.

## Worksheet close and project reopening

The Windows build now saves named worksheet view changes and computed
outputs through autosave and flushes pending state on a normal close.
Portable .pw files retain palette visibility, expanded sections, caret,
vertical position and bounded output recordings. The existing per-user
session settings retain project worksheet tabs and the active worksheet.
Loading the recordings does not execute the worksheet.

The Windows offscreen tests passed for a normal Studio close with source
autosave off, autosaving generated results, restoring a typeset result
and plot preview, clearing recorded outputs, and restoring project tabs
with or without startup session restore. The focused CTest run passed
six suites covering the worksheet, desktop shell, project navigation,
project lifecycle, Help and Command Window. The broader penta_gui_tests
target remains blocked by existing tests that call the unavailable
CommandWindow::centerCursor method. Physical desktop validation was
outside this test run.
