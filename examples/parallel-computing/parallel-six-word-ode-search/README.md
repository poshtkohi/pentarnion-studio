# Parallel search over six Pentarnion ODE words

Open `project.pprj`, select `search.p`, and press **F5**. The Command
Window reports discovery, validation and saved candidates while the search
runs. On Windows, `./run-search.ps1` starts the same search in the terminal.

## Search controls

The default searches for 1,000 distinct chaotic candidates. Use a smaller
`target_candidates` or set `global_pair_budget` for a short trial.
`target_periodic_candidates` can save periodic candidates alongside the
chaos results. Each batch uses the same coefficient pairs and initial states
at every gamma value and for all six words. Each class counts toward its
own target. The Command Window reports screens, verification attempts and
exports, including counts per gamma.

| Setting | Default | Meaning |
| --- | ---: | --- |
| `chaos_focus` | `true` | Direct stretching screen and sparse/dense search. Set `false` to search for periodic orbits on the recurrence-first grid |
| `target_candidates` | 1000 | Chaotic candidates to save, or periodic candidates when `chaos_focus=false` |
| `target_periodic_candidates` | 0 | Additional periodic candidates to save in chaos mode |
| `gamma_min`, `gamma_max` | 0.5, 1 | Inclusive bounds for the multiplication-table parameter. Choose bounds in [0, 1] |
| `gamma_samples` | 5 | Use one sample with equal bounds for a fixed gamma. Use at least two equally spaced samples with increasing bounds for a sweep |
| `coefficient_family_radius` | 0.18 | Relative distance within both A and B that defines a nearby coefficient pair. Zero disables the family limit |
| `candidates_per_word_and_family` | 2 | Maximum saved chaotic representatives of nearby coefficients for the same word, across global and local batches |
| `trajectory_minimum_distance` | 0.04 | Minimum distance between full-state trajectory fingerprints. Zero disables the fingerprint check |
| `save_similar_plots` | `true` | Export verified cases classified as similar. Set `false` to save only the cases that count toward the target |
| `workers` | 64 | Requested native workers |
| `async_groups` | `true` | Overlap screening and validation across words and gamma values. Set `false` to process groups one at a time for comparison |
| `coefficient_pairs_per_batch` | 12 | Coefficient pairs per global batch |
| `initial_guesses_per_model` | 8 | Initial states per coefficient pair and word |
| `validation_batch_size` | 32 | Maximum trajectories per verification call |
| `validations_per_word` | 16 | Maximum promoted trajectories per gamma, word and batch in chaos mode |
| `global_pair_budget` | 0 | Maximum total global coefficient pairs. Each pair is tested at every gamma. Zero uses the available catalogues |
| `sparse_maximum` | 4 | Maximum nonzero coordinates in each of A and B for the sparse group |
| `local_pairs_per_batch` | 4 | Nearby coefficient pairs after two global batches once a chaos seed is confirmed. Zero disables refinement |
| `local_radius` | 0.18 | Relative perturbation scale for nonzero coefficients and initial states |
| `local_neighborhoods` | 64 | Maximum distinct global seed neighborhoods reserved for refinement |
| `local_neighborhood_radius` | 0.30 | Nearby global coefficients share one refinement neighborhood |
| `local_candidates_per_neighborhood` | 2 | Maximum counted local results per gamma and neighborhood across all six words |
| `screen_minimum`, `validation_minimum` | 0.02, 0.04 | Stretching thresholds per unit of time |
| `chaos_horizons` | 120, 360 | Two increasing replay durations in chaos mode |
| `chaos_max_steps`, `chaos_max_seconds` | 500000, 16 | Work limits per long replay |
| `quadratic_strengths` | 0.35, 0.6, 1, 1.5, 2.25, 3 | Positive norms for B |
| `first_pair` | 1 | First position in each active global catalogue |
| `shuffle_order` | `false` | Set to `true` to vary global and initial traversal |
| `shuffle_seed` | Set in search.p | Seed for local refinement and any shuffled order. Zero chooses a fresh seed |
| `image_width`, `image_height` | 920, 620 | Saved PNG dimensions in pixels |
| `trajectory_samples` | 48000 | Samples across the full final replay interval |
| `trajectory_axes` | `"i, j, k"` | Specify x, y and z in order, or use `"auto"` to choose axes from the trajectory |
| `show_lyapunov` | `true` | Show the largest finite-time Lyapunov exponent on the 3D plot and in the Command Window when available |

Keep the product of either coefficient batch size and the number of
initial guesses at most 256. A global batch size of one allows all 242
signed ternary initial directions.

For a full interval sweep, set `gamma_min=0`, `gamma_max=1` and
`gamma_samples=5` in `search.p`. This tests 0, 0.25, 0.5, 0.75 and 1.
With the queue enabled, each word and gamma forms one group. A group starts
validation as soon as screening selects its shortlist, while other groups
can still be screening. All workers share the scheduler's CPU allowance.
When a group has more trajectories than active jobs, its native solver can
use idle workers within that allowance. Studio receives and processes results
by gamma and word, so candidate IDs, archive comparisons and refinement
seeds follow the same order as the sequential search. The Command Window
reports received groups and peak scheduler activity.

A multi-gamma run finishes all groups in the current batch before checking
the target again and can save extra distinct candidates in its final batch.
In a fixed-gamma chaos run, groups run in order while an optional periodic
quota still affects which trajectories advance. A long campaign that reaches
the task-admission allowance continues with native parallelism within each
group. The saved model and validation JSON record each candidate's gamma.

## Coefficients and search order

At each γ, the model is `p' = A*p + W(B,p,p)`. The six words are
`B*(p*p)`, `(B*p)*p`, `(p*B)*p`, `p*(B*p)`, `(p*p)*B` and `p*(p*B)`.
The finite global catalogue starts from 242 nonzero signed ternary directions
for A, 240 nonreal directions for B and the configured strengths. The chaos
search alternates sparse and broader batches. Indexed weights vary the relative
magnitudes within each support, with A normalized to one and B scaled to its
chosen norm. Confirmed global results nominate local neighborhoods. Each gets
one refinement batch, preserving the seed's coefficient supports and norms
and trying nearby initial states. Every gamma receives the same local
refinement pairs and starts. Local results do not nominate new seeds.

Coprime strides visit each global catalogue once. The Command Window prints
the seed and shuffled traversal settings. The global search starts from the
declared grid. One saved trajectory per class can count for a given gamma,
pair and word within a batch.

## Validation and saved files

The explicit Runge–Kutta screen integrates the five state coordinates and one
renormalized tangent direction. It ranks bounded cases by growth over four
post-transient windows. Trajectories with four qualifying windows rank first.
Trajectories with three qualifying windows and sufficient mean growth can also
advance. An early near-return is optional in chaos mode.

The search excludes a start from the chaos count if the pure coordinates of
(A), (B) and (p_0) all have a common direction, within double roundoff.
In that case the trajectory stays in a closed complex slice and each word
gives the same autonomous planar quadratic equation. Growth transverse to
the slice can occur even for a periodic trajectory. Other initial states for
the same coefficient pair are evaluated individually.

Validation runs tighter BDF and Adams replays at two horizons. It checks
boundedness, the full Lyapunov spectra and consistency across time windows,
solvers and horizons. The persistence score is the smallest leading exponent
across the late validation windows of both solvers. Each nearby periodic
orbit found by shooting is recorded separately, with a flag indicating
whether it matches the observed trajectory. The chaos label records finite-time
numerical evidence.

The chaos archive checks the verified candidates before saving. At each gamma,
the family limit is shared by local refinement and global search. A second
check compares five-dimensional replays across all words at the same gamma.
It uses the normalized covariance spectrum, the distribution of distances
from the trajectory center, and the sizes of displacements at four time lags.
The comparison is independent of the chosen plot axes, overall amplitude and
starting phase to the extent that the sampled time window resolves the motion.
The search target counts saved representatives. With `save_similar_plots=true`,
verified variants also get both plots, model source and validation data in the
same run directory. The Command Window identifies each one and its multiplication
word as “Saved similar case”. Local quotas apply to counted representatives.
Multi-gamma sweeps and targets above 4,096 use a history of up to 4,096
saved representatives, comparing entries at the current gamma.

Each run writes into one directory under `results`. A shared numbered prefix
identifies its runnable `.p` model, validation JSON, five-coordinate time-series
PNG and 3D trajectory PNG. Set `trajectory_axes` to `"auto"` to choose the
three coordinates from the post-transient samples, or list three distinct
coordinates from `1`, `i`, `j`, `k`, and `ell` to assign x, y and z.
For example, `"1,j,ell"` uses the scalar coordinate on x. You can also
write the fifth coordinate as `l` or `ℓ`. The export fits
the viewing angle to those axes and records them in the JSON. Use `"fixed"`
for the original `i,j,k` axes and viewing angle. The time-series plot
always shows all five coordinates.
The Lyapunov label uses the largest estimate from the final verification
horizon. The JSON retains the full spectra and the verification diagnostics.
The plots replay the original initial state
with the final validation method, tolerances and horizon on their own output
grid. Studio writes both losslessly compressed PNGs directly to disk. The
trajectory uses every post-transient sample. The time-series plot preserves local
extrema while reducing each coordinate to at most 2,000 points. The validation
JSON records the actual sample counts. Completed files remain available if the
run stops early.
