% Reuse the same run path to resume. Completed committed IDs are skipped.
import "coefficient-model.p" as science;
integer rows_to_search=10000;
integer workers=2;
integer mixed=1;
callback solve=@(integer row_id)=>science.integrate_candidate(row_id,mixed);
parlimits(options(rows=10000,solves=10000,operations=100000000,admissions=128));
tic;
streamed=parmap_async(solve,1:rows_to_search,options(workers=workers,seed=637,schedule="guided",grain=16,
    queue=64,checkpoint="live-coefficients.json",checkpoint_every=32));
integer new_rows=0;
integer total_steps=0;
integer total_rhs=0;
matrix seen=zeros(rows_to_search,1);
while (1) {
    record completion=parreceive(streamed);
    if (completion.state=="exhausted") { break; }
    assert(completion.state=="succeeded",completion.error_message);
    record candidate=completion.value;
    assert(completion.row==candidate.row && candidate.row>=1 && candidate.row<=rows_to_search);
    assert(seen(candidate.row)==0);
    seen(candidate.row)=1;
    new_rows=new_rows+1;
    total_steps=total_steps+candidate.steps;
    total_rhs=total_rhs+candidate.rhs_evaluations;
}
real seconds=toc();
display("New rows, BDF steps, RHS evaluations and seconds",new_rows,total_steps,total_rhs,seconds);
display(parstreaminfo(streamed));
parclose(streamed);
