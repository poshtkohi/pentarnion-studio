% The exact trajectory is x(t)=t, and the three history rows place a knot at -1.
use_algebra("A_gamma",gamma=1);
native function real uniform_motion(real t,real current,real past) { return 1; }
native function real turning_lag(real t,real current,real centre,real offset) {
    real displacement=current-centre;
    return t+1+displacement*displacement+offset;
}
record basic=ddesolve_state(@uniform_motion,@turning_lag,[0;0;0],
    options(duration=.5,step=.5,min_delay=.875,max_delay=2,align_events=1,event_scan_substeps=1,
        delay_parameters=options(centre=.1875,offset=0)));
assert(basic.event_count==0 && basic.event_rate_evaluations==0);

record grazing=ddesolve_state(@uniform_motion,@turning_lag,[0;0;0],
    options(duration=.5,step=.5,min_delay=.875,max_delay=2,align_events=1,event_scan_substeps=1,
        event_search="stationary",delay_parameters=options(centre=.1875,offset=0)));
assert(grazing.event_count==1 && grazing.event_rate_evaluations>0);
assert(abs(grazing.events(1,1)-.1875)<1e-9 && grazing.events(1,3)==-1);
assert(grazing.event_evidence(1,1)==2 && grazing.event_evidence(1,2)<1e-10);

record hidden_pair=ddesolve_state(@uniform_motion,@turning_lag,[0;0;0],
    options(duration=.5,step=.5,min_delay=.875,max_delay=2,align_events=1,event_scan_substeps=1,
        event_search="stationary",delay_parameters=options(centre=.25,offset=-1/256)));
assert(hidden_pair.event_count==2 && abs(hidden_pair.values(end,1)-.5)<1e-13);
assert(abs(hidden_pair.events(1,1)-.1875)<1e-9 && abs(hidden_pair.events(2,1)-.3125)<1e-9);
assert(hidden_pair.event_evidence(1,1)==1 && hidden_pair.event_evidence(2,1)==1);
display("Stationary contact candidate",grazing.events,grazing.event_evidence);
display("Two crossings exposed by a turning point",hidden_pair.events,hidden_pair.event_evidence);
