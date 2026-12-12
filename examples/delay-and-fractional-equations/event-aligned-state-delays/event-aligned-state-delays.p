% Align two feedback delays at the initial point and its propagated crossings.
use_algebra("A_gamma",gamma=1);
native function real short_lag(real t,real current) { return .625+.125*current; }
native function real long_lag(real t,real current) { return .9375+.125*current; }
native function real feedback(real t,real current,real first,real second) {
    return 1+2*(first-current+.625+.125*current)+.5*(second-current+.9375+.125*current);
}
record aligned=ddesolve_state(@feedback,(@short_lag,@long_lag),[-1.25;0],
    options(t0=3,duration=2,step=.375,min_delay=[.625,.9375],max_delay=[.875,1.25],
        align_events=1,event_tolerance=1e-11));
assert(aligned.events_aligned==1 && aligned.event_count==5);
assert(abs(aligned.values(end)-2)<1e-12);
assert(abs(aligned.events(1,1)-(3+5/7))<1e-9 && aligned.events(1,2)==1);
assert(abs(aligned.events(2,1)-(3+15/14))<1e-9 && aligned.events(2,2)==2);
assert(abs(aligned.events(3,1)-(3+75/49))<1e-9);
assert(aligned.events(2,3)==3 && aligned.events(3,3)==aligned.events(1,1));
display("Event time, lag index, and source time",aligned.events);
