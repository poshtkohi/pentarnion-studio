syms t x z r real;

% An analytic history with nonrational but exactly compatible startup jets.
symbolic history=exp(1)*(1+t)+t^2*(t+1/4)^2*sin(t);
record tube=sympoly("certify_neutral_delay",r,x,options(
    analytic=1,time=t,delayed=z,delayed_derivatives=r,history=history,lag=rational("1/4"),
    history_lower=rational("-1/2"),upper=rational("3/8"),step=rational("1/32")));
assert(tube.trajectory_complete==1 && tube.analytic==1 && tube.symbolic_startup==1);
assert(tube.verification=="outward_analytic_method_of_steps_verified");
display("Analytic history certified through",tube.proved_until);

% Present-state and explicit-time events on a separately checked continuation.
record events=sympoly("certify_neutral_delay",r,x,options(
    analytic=1,time=t,delayed=z,delayed_derivatives=r,history=1+t,lag=rational("1/4"),
    history_lower=rational("-1/2"),upper=rational("3/8"),step=rational("1/32"),
    events=[sin(x-73/64);(t-9/64)^2;x+7]));
assert(events.trajectory_complete==1 && events.event_crossing_count==1);
assert(events.event_unresolved_pairs>0 && events.event_coverage_complete==0);
display("Unique transverse crossings",events.event_crossing_count);
display("Unresolved slab/event pairs",events.event_unresolved_pairs);

% Both crossings occur in one solver slab with matching endpoint signs.
record hidden=sympoly("certify_neutral_delay",r,x,options(
    time=t,delayed=z,delayed_derivatives=r,history=1+t,lag=rational("1/4"),
    history_lower=rational("-1/2"),upper=rational("1/4"),step=rational("1/4"),
    events=(x-67/64)*(x-73/64),event_bisections=4));
assert(hidden.slab_count==1 && hidden.event_crossing_count==2);
assert(hidden.event_coverage_complete==1);
display("Crossings discovered inside one solution slab",hidden.event_crossing_count);
