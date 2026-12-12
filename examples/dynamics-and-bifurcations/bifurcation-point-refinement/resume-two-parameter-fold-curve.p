% Restart only at an accepted pseudo-arclength row.
ode fold_locus(t,real x;real mu,real nu) { x'=mu+nu*nu-x*x; }
record reference=refinebifurcation(fold_locus,[0],options(
    kind="fold",parameter="mu",parameters=options(mu=0,nu=0),tolerance=1e-9,
    curve=options(parameter="nu",points=7,step=.035,max_step=.1)));
record initial_batch=refinebifurcation(fold_locus,[0],options(
    kind="fold",parameter="mu",parameters=options(mu=0,nu=0),tolerance=1e-9,
    curve=options(parameter="nu",points=3,step=.035,max_step=.1)));
record accepted_checkpoint=initial_batch.curve.checkpoint;
assert(accepted_checkpoint.available==1);
assert(accepted_checkpoint.next_step>initial_batch.curve.step_sizes(end));

% Save and reload the exact binary64 controller data using the normal archive.
savearchive("fold-curve-controller.archive.json",accepted_checkpoint,
    options(name="Fold continuation controller",overwrite=1));
record restored_checkpoint=loadarchive("fold-curve-controller.archive.json",accepted_checkpoint);
record continued=refinebifurcation(fold_locus,[0],options(
    kind="fold",parameter="mu",parameters=options(mu=0,nu=0),tolerance=1e-9,
    curve=options(parameter="nu",points=5,step=.035,max_step=.1,resume=restored_checkpoint)));
assert(continued.curve.resumed==1 && continued.curve.completed==1);
assert(continued.curve.primary_parameter==reference.curve.primary_parameter(3:7,:));
assert(continued.curve.secondary_parameter==reference.curve.secondary_parameter(3:7,:));
assert(continued.curve.tangents==reference.curve.tangents(3:7,:));
display("Rows including the repeated checkpoint ",continued.curve.rows);
display("Next accepted predictor step ",continued.curve.checkpoint.next_step);
