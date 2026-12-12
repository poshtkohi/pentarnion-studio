% A 10,000-row coefficient search and serial cross-check on [0,1].
% Change mixed to 0 for the analytic decay workload and workers for the request.
import "coefficient-model.p" as science;
integer rows_to_search=10000;
integer mixed=1;
integer workers=2;
parlimits(options(rows=10000,solves=20001,operations=100000000,admissions=128));
callback solve=@(integer row_id)=>science.integrate_candidate(row_id,mixed);

% Separate the first compile/solve from the warm timed runs.
tic;
record warmup=science.integrate_candidate(1,mixed);
real setup_seconds=toc();
tic;
taskbatch<record> candidates=parmap(solve,1:rows_to_search,
    options(workers=workers,seed=637,grain=16,schedule="guided"));
real parallel_seconds=toc();

integer total_steps=0;
integer total_rhs=0;
integer min_steps=1000000;
integer max_steps=0;
tic;
for (row_id=1:rows_to_search) {
    record candidate=parat(candidates,row_id);
    record reference=science.integrate_candidate(row_id,mixed);
    assert(candidate.row==row_id && reference.row==row_id && candidate.status=="succeeded");
    assert(norm2(candidate.endpoint-reference.endpoint)<1e-18);
    assert(candidate.steps==reference.steps && candidate.rhs_evaluations==reference.rhs_evaluations);
    total_steps=total_steps+candidate.steps;
    total_rhs=total_rhs+candidate.rhs_evaluations;
    if (candidate.steps<min_steps) { min_steps=candidate.steps; }
    if (candidate.steps>max_steps) { max_steps=candidate.steps; }
}
real serial_seconds=toc();
display("Setup, parallel and serial comparison seconds",setup_seconds,parallel_seconds,serial_seconds);
display("Completed rows, steps, RHS evaluations, min and max steps",parcount(candidates),total_steps,total_rhs,min_steps,max_steps);
display(parbatchinfo(candidates));
display(compile_info());
