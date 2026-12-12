# Multidimensional directional compactification

Use `sympoly("compactify_directional",F,variables,options(...))` for 2–5 exact autonomous rational polynomial components of degree up to 16. List the original states, radial and transverse chart states, physical time, and chart time in that order. The one-based `axis` option selects the physical component `x_k=s/z`. The `direction` option gives its sign `s`. Remaining components are `x_i=y_i/z` in original coordinate order.

The appended physical clock has rate `dt/dtau=z^max(0,d-1)`, where `d` is the maximum polynomial degree. The construction verifies the cleared physical field identity and both inverse compositions. The result distinguishes the open physical chart from the regular field on its boundary. Original model conditions stay with the open chart.

Provide `overlap_axis` and `overlap_direction` to reconstruct and verify a second directional chart on a finite overlap. The result records both coordinate maps and the change between the chart clocks. If supplied, `rhs` contains an exact initial vector in the physical coordinates. Physical clock reconstruction is always provided in that case. An analytic finite or infinite escape-time conclusion requires a verified invariant ray, an outward monomial field along the ray, and unrestricted original model domain.

The paired examples cover a finite analytic travel time, transverse boundary dynamics, and a field in all five Pentarnion coordinates.
