PARALLEL SEARCH OVER SIX PENTARNION ODE WORDS

Open project.pprj and run search.p with F5. Set target_candidates to the
number of distinct chaotic models to save and workers to the requested number of
native threads. Set global_pair_budget for a fixed-size trial. The search
tests the same coefficient pairs and starts across every gamma and all six
words. Set gamma_min=0, gamma_max=1 and gamma_samples=5 for an evenly spaced
sweep, or use equal bounds and one sample for a fixed gamma. The Command
Window reports screening, validation and exports for each gamma.
The shared queue overlaps screening and validation across words and gamma
values. Results are saved in gamma and word order. Set async_groups=false
to process one group at a time for comparison.
Shared complex-slice trajectories are excluded from the chaos count.
The search compares verified full-state trajectories and limits repeated
coefficient families at the same gamma before counting saved candidates.
Set save_similar_plots=true (the default) to export verified variants.
Set chaos_focus=false to search for periodic orbits.
Each accepted candidate is saved with runnable model source, validation
metadata, a five-coordinate time series and a 3D trajectory projection.
The 3D plot and Command Window show the largest finite-time Lyapunov
exponent when verification provides one.
See README.md for the numerical criteria and catalogue settings.
