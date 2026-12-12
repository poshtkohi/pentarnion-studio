# Exclude periodic orbits by an exact polynomial energy balance

Use the native symbolic module to exclude all nonstationary periodic orbits of an autonomous real polynomial field in one to six states. The proof covers all real states or a supplied closed rational box. The field and the scalar observable must have unguarded rational polynomial coefficients.

```p
syms x y z real;
symbolic_matrix field=[y;-x-x^3-y;-(1+x^2)*z];
symbolic energy=x^2/2+x^4/4+y^2/2+z^2/2;
record proof=sympoly("exclude_periodic_lyapunov",field,[x;y;z],options(observable=energy));
assert(proof.orbit_excluded==1);
```

The verifier computes the Lie derivative of the observable. By default it checks that its negative is nonnegative. Use `sign=1` to check a nondecreasing observable. If the signed derivative consists of positive rational multiples of even monomials, Studio verifies this automatically. Otherwise, supply `squares` as rows of the form `[positive rational weight, box-coordinate index, polynomial root]`. Index zero uses the weight polynomial 1. Index `i` uses the nonnegative weight polynomial $(x_i-L_i)(U_i-x_i)$ when both `lower` and `upper` are supplied. Studio verifies the resulting weighted-square identity coefficient by coefficient.

A periodic trajectory makes a monotone observable constant along the trajectory. Consequently, every nonnegative summand must vanish along it. On a closed box face the weight polynomial may vanish, so the verifier uses its product with the root polynomial as the zero-drift constraint. Taking successive Lie derivatives gives further constraints that vanish along any periodic trajectory confined to the domain. Studio checks that each field component belongs to the ideal or its radical by exact polynomial identities. Radical membership is certified by a unit identity after adjoining the inverse constraint $1-wF_i$. The auxiliary variable $w$ could equal $1/F_i$ at a putative point with $F_i\ne0$, contradicting that unit identity. The resulting certificate forces the entire field to vanish on any periodic trajectory in the stated domain.

The report's `value` lists the observable, its Lie derivative and the residual of the sign identity. `sign_certificate_verified` verifies the monotone observable. `zero_set_stationarity_verified` verifies stationarity on the invariant subset of the zero-drift set obtained by Lie prolongation. Individual points of the original zero-drift set can have a nonzero field. Use `proof_report` to retrieve the domain, weighted-square terms, generator origins and exact membership multipliers. The proof also covers constant drift and zero fields. The field need not point inward on every face. A closed-box certificate applies to periodic orbits that remain wholly inside that box.

Set `max_rounds` between zero and eight to bound the number of Lie-prolongation rounds. The default is four. The search retains up to sixteen zero-drift generators and accepts up to twenty-four witness rows. A result with `orbit_excluded=0` leaves the question open. In particular, a valid sign identity can coexist with nonstationary periodic orbits in its zero-drift set. See [damped spatial flows](../examples/validated-dynamics/periodic-lyapunov-exclusion/damped-spatial-flows.p) and the [worksheet](../examples/validated-dynamics/periodic-lyapunov-exclusion/damped-spatial-flows.pw).
