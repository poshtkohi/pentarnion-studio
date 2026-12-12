# Certified travel and escape time in directional charts

Use `sympoly("certify_directional_escape",F,X,options(box=B,axis=1))`
on exact real polynomial fields of one to five states and total degree
at most twelve. `axis` selects the original radial state, and
`direction` selects its sign \(\sigma\). The chart is
\(x_{\rm axis}=\sigma/z^{m_{\rm axis}}\), \(x_j=w_j/z^{m_j}\) for
the remaining states. The optional `weights` column gives the positive
integers \(m_j\) in physical state order, from one to four. The default
is one in every coordinate.
Use one exact `[lower,upper]` box row for \(z\) and then each \(w_j\) in
state order. The first row is \([0,z_{\max}]\). Set an optional
`initial_radius` in \((0,z_{\max}]\) and `target_radius` in
\([0,\mathrm{initial\_radius})\). They default to \(z_{\max}\) and zero.
A zero target means escape to infinity.

For each term \(x^\eta\) in \(F_i\), assign weighted degree
\(\sum_j m_j\eta_j\). Choose \(k\) as the maximum of these degrees
minus the output weight \(m_i\), or zero if larger. The regular chart
equations give \(z'=-zA(z,w)\) and \(dt/d\tau=z^k\). Unit weights reduce
to \(k=\max(0,\deg F-1)\).
Exact rational interval arithmetic bounds \(0<a\leq A\leq b\) and checks
inward or tangent transverse faces, subdividing up to
`subdivision_depth` (default four, maximum eight) when necessary.
These witnesses make the box forward invariant. Every interior radial
coordinate decreases to zero while the slopes stay bounded.

For \(k>0\), `value` contains the exact lower and upper time bounds
\[
 \frac{z_{\mathrm{initial}}^k-z_{\mathrm{target}}^k}{kb},\qquad
 \frac{z_{\mathrm{initial}}^k-z_{\mathrm{target}}^k}{ka}.
\]
For \(k=0\) the analogous interval uses
\(\log(z_{\mathrm{initial}}/z_{\mathrm{target}})\), and a zero target
requires infinite physical time. These bounds apply to every allowed
initial transverse state, including trajectories outside invariant rays.
The report retains the chart vector field, radial interval, clock power,
and face certificates. If a required box inequality is unresolved, no
time interval is asserted.

[Program and worksheet](../examples/validated-dynamics/directional-escape-time)

[Kaname Matsue, On blow-up solutions of differential equations with Poincaré-type compactifications](https://arxiv.org/abs/1611.06346)
