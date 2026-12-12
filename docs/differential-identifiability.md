# Differential identifiability for rational ODEs with known input jets

`sympoly("differential_identifiability",[F;H],X,options(...))` checks
which unknown initial states and parameters can be recovered locally
from exact observations. Put the right-hand sides of the state equations
in the column F and one to four observations below them in H. X is the
column of declared real state symbols. Use `parameters` for an optional
column of declared unknown constants and `combinations` for an optional
column of exact rational expressions whose identifiability is in question.
Use `max_order` from 0 to 8 to set the highest output derivative checked.
The default is the number of states and parameters. Use `time=t` for
an optional known clock with derivative one. Use `input_jets` to
supply one row per known input, for example `[u,u1,u2;v,v1,v2]`.
List consecutive derivative orders beginning at zero in each row.
The states, parameters, clock and every supplied input derivative
must be distinct. The exact polynomial ring holds up to eight symbols
in total. Original dynamics, observations, combinations and source
guards can use the clock and input values. Higher derivatives enter
through the jet shift. General multivariate fraction reduction uses
optional FLINT. The driven example uses that backend for multivariate
rational rank pivots.

The solver appends total derivatives of each observation. It uses the
state equation for each state, advances the clock at unit rate, and
shifts each input derivative to the next entry in its row. It holds the
entire known part fixed in the Jacobian with respect to the unknown
initial states and parameters. The solver independently verifies rank,
reconstruction from original jet rows, and a basis of directions
tangent to the local fibres. `closure=1` means either that the
Jacobian has full column rank or that the next derivatives of every
observation lie in the preceding span. The latter check certifies closure
at all orders for independent known inputs. The Lie derivative of a
relative differential is the relative differential of the total
derivative because the known coordinates evolve independently of
the unknown states and parameters. The product rule extends the
verified span relations to future orders over the corresponding
field of higher known jets. The rows of `value` list derivative orders from
zero upward. Its columns follow the supplied observation order.

Within the certified open domain, slopes along the fibre distinguish
`locally_identifiable` from `locally_ambiguous`. If the search stops at
`max_order` or runs out of supplied input derivatives before closure,
it retains local identification already proved and marks the other
tests `unresolved_beyond_order`. The report uses `closure_reason`
to distinguish `order_limit` from `input_jet_limit`.
`parameter_rank` is the augmented rank minus the state-only rank. It
counts independent observable parameter directions with the initial states
unknown. `identified_parameters` counts scalar parameters individually
identified. They can differ. Read the exact tests and witnesses from
`parameter_statuses` and `combination_statuses`. The returned `data`
also includes the full jet Jacobian, the span coefficients, the independent
jet row indices, the rank history and the ambiguity directions.

`domain_conditions` retains original nonzero and strict sign guards,
including poles canceled during normalization. `regularity_conditions`
lists additional restrictions from the displayed rank and ambiguity
witnesses. The local conclusions apply where these open conditions hold.
Specializations on excluded loci may require a new analysis. Global
uniqueness, singular branch decomposition and imposing a specific
input law are outside this operation. A fixed input must satisfy the
reported excitation conditions. For example, `x'=a+b*u` with output
`x` separates `a,b` at second order when `u1` is nonzero. With a
constant known input, that particular rank certificate does not apply.

The example identifies the sum `a+b` in `x' = a+b` with `x` observed,
even though every sufficiently small change to `a` can be canceled by
a corresponding change to `b`. It also checks that the squared output
`x^2` can identify `x` locally away from the singular locus.

[Autonomous example](../examples/inference-and-experiment-design/exact-differential-identifiability)
[Driven example](../examples/inference-and-experiment-design/driven-differential-identifiability)

[Structural Identifiability of Dynamic Systems Biology Models](https://journals.plos.org/ploscompbiol/article?id=10.1371/journal.pcbi.1005153)
