% A matched Pentarnion scalar-slice experiment with exact coefficient lowering.
use_algebra("A_gamma",gamma=1);
ode word_model(t,pentarnion state;real decay,real forcing) {
    state'=forcing-decay*(state*state);
}
matrix rows=[1,2;1,3;2,2];
matrix initial_state=[1,0,0,0,0];
record plan=discoverplan(word_model,initial_state,options(parameter_rows=rows));
assert(plan.runs==3);
record runs=discover(word_model,initial_state,options(parameter_rows=rows,threads=2,
    t1=3.0,sample_step=0.05,rtol=1e-10,atol=1e-12));
assert(runs.completed==3);
record replay=experimentrun(word_model,runs,1);
assert(norm(replay.values(:,2:5),"fro")<1e-14);
figure(1,"Name","Pentarnion scalar-slice trajectory");
plot(replay.t,replay.values(:,1));
title("First joint parameter row");
xlabel("Physical time");
ylabel("Scalar coefficient");

% Preserve the original algebra equation and verify the scalar slice.
syms scalar_state physical_time chart_state chart_time real;
pentarnion exact_state=scalar_state+0*i;
pentarnion exact_field=2-(exact_state*exact_state);
symbolic_matrix lowered=symcomponents(exact_field);
assert(symzero(lowered(1)-(2-scalar_state^2))=="proved");
assert(symzero(lowered(2))=="proved" && symzero(lowered(3))=="proved");
assert(symzero(lowered(4))=="proved" && symzero(lowered(5))=="proved");
mathdisplay(exact_field);

% Use the actual binary64 candidate, then verify a separate exact rational box.
real candidate=replay.values(end,1);
record refined=sympoly("mp_refine_root",lowered(1),scalar_state,
    options(initial=exactbinary(candidate),digits=100,tolerance="1e-75"));
assert(refined.evidence=="numerical_convergence");
mathdisplay(refined);
record certificate=sympoly("certify_equilibrium",lowered(1),scalar_state,
    options(lower=symexact("1.4142"),upper=symexact("1.4143"),bits=192));
assert(certificate.evidence=="interval_certified");
mathdisplay(certificate);

% Compactification and physical time are separate claims from the preceding run.
record escape_case=sympoly("compactify",scalar_state^2,
    [scalar_state;chart_state;physical_time;chart_time],options(initial=2));
assert(escape_case.evidence=="exact_identity_checked");
mathdisplay(escape_case);

% Persist the scientific records and reproduce the figure.
record study=options(experiments=runs,refinement=refined,certificate=certificate,compactification=escape_case);
savearchive("algebra-word-study.archive.json",study,options(name="Pentarnion scalar-slice equilibrium",overwrite=1));
exportgraphics("algebra-word-trajectory.png",options(width_cm=16,height_cm=10,dpi=120,overwrite=1));

record multiple_root=sympoly("mp_refine_root",(scalar_state-1)^4,scalar_state,
    options(initial="1",digits=80,tolerance="1e-30"));
assert(multiple_root.evidence=="numerical_convergence");
