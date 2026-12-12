syms t x z r real;

% Continuous history with different slopes at the shared knot.
record analytic_retarded=sympoly("certify_retarded_delay",1+sin(z)^2,x,options(
    time=t,delayed=z,history=[1+t,3/2+2*t],history_knots=rational("-1/2"),
    lag=1/4+(1-cos(x))/32,rhs_denominator=2+cos(x),
    history_lower=-1,upper=rational("1/2"),step=rational("1/32"),analytic=1));
assert(analytic_retarded.trajectory_complete==1 && analytic_retarded.post_zero_slabs>0);
assert(analytic_retarded.history_piece_count==2);

% Even and odd contacts proved from exact jets on a smooth history slab.
record contacts=sympoly("certify_retarded_delay",1+(z-1)^2,x,options(time=t,delayed=z,
    history=1,lag=rational("1/2"),history_lower=-1,upper=rational("1/2"),step=rational("1/4"),
    events=[x-1-t+1-cos(t-1/8);x-1-t+cos(t-1/8)-1+(t-1/8)^2/2;x-1-t+sin(t-1/8)-(t-1/8)],
    analytic=1,event_jet_order=4,event_contact_times=rational("1/8")));
assert(contacts.event_jet_count==3 && contacts.event_grazing_count==2 && contacts.event_crossing_count==1);
display("Factor-free contacts",contacts.event_jet_count);

% An elementary history denominator stays separated from zero.
record rich_history=sympoly("certify_neutral_delay",t*r,x,options(time=t,delayed=z,
    delayed_derivatives=r,history=1,history_denominator=2+cos(t),lag=rational("1/4"),
    history_lower=rational("-1/2"),upper=rational("1/2"),step=rational("1/32"),analytic=1));
assert(rich_history.trajectory_complete==1 && rich_history.symbolic_startup==1);
display("Neutral prefix through",rich_history.proved_until);
