# Validated derivatives of local return maps

Set `return_linearization=1` in `discover_spatial_orbit`,
`search_spatial_orbits`, or `scan_spatial_orbits`. The method uses
the certified periodic solution and its period enclosure. Validation
requires a guarded exact rational autonomous field in two to six states
and a transverse affine section.

The solver encloses every segment's state transition matrix and composes
them into $M=D\Phi_T$. Let $E$ embed the free section coordinates, let
$n$ be the section normal and let $F$ be the vector field at the return.
The return-time derivative is $-(n^TME)/(n^TF)$. Adding $F$ times this
time derivative to $ME$ and retaining the free rows gives the local
section-map derivative. The normal velocity interval must exclude zero.
A missing transverse bound gives an unresolved result.

Each `return_map` certificate records the period's state transition matrix,
the return-time gradient, and the section derivative in row order. When
the least period is verified the certificate applies to the first return
to a sufficiently small neighborhood of the periodic point within the
section. Otherwise it covers the local return branch near the certified
positive time. A strict interval infinity-norm bound below one verifies
contraction in the reported section coordinates. Failure to prove this
bound leaves stability unclassified.

The optional matrix integration shares the reported slab allowance. An
already validated periodic orbit remains valid if its derivative is
unresolved. `return_map_verified` and `return_map_status` summarize a
single discovery. The bounded and regional searches report
`return_map_verified_count` and retain each checked matrix in the proof
ledger.

[Script and worksheet](../examples/validated-dynamics/validated-return-map-derivatives)
