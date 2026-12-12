% Rows are sample times, columns are separate paths.
matrix times=[0;0.25;1;2];
matrix paths=[1,0,0,0;0,1,0.5,0;1,1,0.7,0;2,2,0.9,1];
record crossing=sde_passage(times,paths,1);
assert(crossing.event_count==3 && crossing.censored_count==1);
assert(crossing.first_hit_index==[1;2;0;4]);
assert(crossing.event_or_censor_time==[0;0.25;2;2]);
assert(crossing.hit(3)==0 && crossing.hit(4)==1);
assert(crossing.probability==0.75);
assert(abs(crossing.probability_lower-0.3006418425824)<1e-12);
assert(abs(crossing.probability_upper-0.9544127391903)<1e-12);

% A seeded simulation supplies the same time-by-path layout.
record model=sdesolve_geometric(0.25,0,2,options(duration=1,steps=8,paths=12,seed=2026));
record threshold_report=sde_passage(model.t,model.values,2.2,options(direction="above",confidence=0.9));
assert(threshold_report.event_count==12);
assert(threshold_report.first_hit_index(1)==5 && threshold_report.event_or_censor_time(1)==0.5);
assert(threshold_report.probability_upper==1);
display("Sampled hit probability",crossing.probability);
display("Wilson confidence limits",[crossing.probability_lower,crossing.probability_upper]);
