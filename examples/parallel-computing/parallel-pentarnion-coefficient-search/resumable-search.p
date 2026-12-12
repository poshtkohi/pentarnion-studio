% Run again with the same project-local JSON path to reuse completed samples.
import "coefficient-model.p" as science;
integer mixed=1;
callback solve=@(integer row_id)=>science.integrate_candidate(row_id,mixed);
parlimits(options(rows=10000,solves=10000,operations=100000000,admissions=2048));
taskbatch<record> candidates=parcheckpoint(solve,1:24,"coefficient-search.json",
    options(workers=2,seed=637,grain=8,schedule="guided"));
for (row_id=1:24) { assert(parat(candidates,row_id).row==row_id); }
display("Restored or newly completed rows",parcount(candidates));
