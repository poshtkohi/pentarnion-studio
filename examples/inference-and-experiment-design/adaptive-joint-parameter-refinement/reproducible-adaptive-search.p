% Adaptive parameter proposals for a single model, initial state and gamma.
ode growth_drift(t,real u;real rate,real forcing) {
    u'=rate*u-forcing;
}
matrix seed_rows=[-1,0.8;1,0.8;-1,1.2;1,1.2];
matrix seed_ids=[101;102;103;104];
matrix lower=[-1,0.8];
matrix upper=[1,1.2];

record seed_runs=discover(growth_drift,[1],options(parameter_rows=seed_rows,t1=20,
    sample_step=0.1,escape_radius=3,threads=2));
matrix classes=seed_runs.status_codes;
for (run_index=1:4) {
    if(classes(run_index)>=6) { classes(run_index)=-1; }
}
record proposal=refinerows(seed_rows,classes,lower,upper,
    options(ids=seed_ids,samples=4,explore=1,seed=17,round=1));
record replay_proposal=refinerows(seed_rows,classes,lower,upper,
    options(ids=seed_ids,samples=4,explore=1,seed=17,round=1));
assert(proposal.count>=1);
assert(proposal.parameter_rows==replay_proposal.parameter_rows);
assert(proposal.candidate_ids==replay_proposal.candidate_ids);
assert(proposal.parent_ids==replay_proposal.parent_ids);
display("Candidate ID, two parent IDs, and proposal type");
display([proposal.candidate_ids,proposal.parent_ids,proposal.proposal_codes]);

record preflight=discoverplan(growth_drift,[1],options(parameter_rows=proposal.parameter_rows,
    t1=20,sample_step=0.1,escape_radius=3));
assert(preflight.runs==proposal.count);
record refined_runs=discover(growth_drift,[1],options(parameter_rows=proposal.parameter_rows,
    t1=20,sample_step=0.1,escape_radius=3,threads=2,checkpoint="adaptive-example.checkpoint",overwrite=1));
record resumed_runs=discover(growth_drift,[1],options(parameter_rows=proposal.parameter_rows,
    t1=20,sample_step=0.1,escape_radius=3,threads=1,checkpoint="adaptive-example.checkpoint",resume=1));
assert(refined_runs.status_codes==resumed_runs.status_codes);
assert(resumed_runs.restored==proposal.count);
display("The checkpoint retained the proposed rows and their completed native runs.");
display([proposal.candidate_ids,proposal.parameter_rows,resumed_runs.status_codes]);

% Preserve the selection inputs and the proposal IDs with the numerical results.
record study=options(seed_rows=seed_rows,seed_classes=classes,seed_ids=seed_ids,
    proposal=proposal,refined_runs=resumed_runs);
savearchive("adaptive-parameter-example.archive.json",study,
    options(name="Reproducible adaptive joint parameter refinement",overwrite=1));

figure(1,"Name","Observed statuses on the initial parameter grid");
imagesc([-1,1],[0.8,1.2],[classes(1),classes(2);classes(3),classes(4)]);
xlabel("Linear growth rate");
ylabel("Forcing");
title("Finite-horizon status codes: 2 equilibrium, 5 escape, -1 unresolved");
exportgraphics("adaptive-seed-grid.png",options(width_cm=16,height_cm=10,dpi=120,overwrite=1));
