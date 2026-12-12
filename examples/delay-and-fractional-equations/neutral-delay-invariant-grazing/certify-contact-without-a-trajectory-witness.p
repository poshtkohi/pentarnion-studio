syms t x u zx zu rx ru real;

% The delayed derivative drives u. The model preserves x-u^2.
record contact=sympoly("certify_neutral_delay",[2*u*ru;ru],[x;u],options(
    time=t,delayed=[zx;zu],delayed_derivatives=[rx;ru],
    history=[(t-9/64)^2;t-9/64],lag=rational("1/4"),
    history_lower=rational("-1/2"),upper=rational("1/4"),step=rational("1/4"),
    events=x,event_grazing=1,event_invariants=x-u^2));
assert(contact.trajectory_complete==1 && contact.event_invariants_verified==1);
assert(contact.event_grazing_count==1 && contact.event_crossing_count==0);
assert(contact.event_coverage_complete==1);
display("Certified grazing contacts of the state threshold x=0",contact.event_grazing_count);

% A contact on a shared solver boundary is recorded once.
record boundary=sympoly("certify_neutral_delay",[2*u*ru;ru],[x;u],options(
    time=t,delayed=[zx;zu],delayed_derivatives=[rx;ru],
    history=[(t-1/8)^2;t-1/8],lag=rational("1/4"),
    history_lower=rational("-1/2"),upper=rational("1/4"),step=rational("1/8"),
    events=x,event_grazing=1,event_invariants=x-u^2));
assert(boundary.slab_count==2 && boundary.event_grazing_count==1);
assert(boundary.event_coverage_complete==1);

% This history is compatible, but the modified field loses the invariant.
record shifted=sympoly("certify_neutral_delay",[2*u*ru+1/10;ru],[x;u],options(
    time=t,delayed=[zx;zu],delayed_derivatives=[rx;ru],
    history=[(t-9/64)^2+t/10;t-9/64],lag=rational("1/4"),
    history_lower=rational("-1/2"),upper=rational("1/4"),step=rational("1/4"),
    events=x,event_grazing=1,event_invariants=x-u^2));
assert(shifted.trajectory_complete==1 && shifted.event_invariants_verified==0);
assert(shifted.event_grazing_count==0);
display("Grazing contacts certified with the unpreserved relation",shifted.event_grazing_count);
