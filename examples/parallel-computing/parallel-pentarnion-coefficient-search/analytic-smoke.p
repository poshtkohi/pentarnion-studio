% Small analytic and serial comparisons at one and two worker requests.
import "coefficient-model.p" as science;
callback solve=@(integer row_id)=>science.integrate_candidate(row_id,0);
taskbatch<record> first=parmap(solve,1:8,options(workers=1,seed=637,schedule="static",grain=3));
taskbatch<record> second=parmap(solve,1:8,options(workers=2,seed=637,schedule="guided",grain=2));
for (row_id=1:8) {
    record reference=science.integrate_candidate(row_id,0);
    record one=parat(first,row_id);
    record two=parat(second,row_id);
    assert(one.row==row_id && two.row==row_id);
    assert(norm2(one.endpoint-reference.endpoint)<1e-18);
    assert(norm2(two.endpoint-reference.endpoint)<1e-18);
}
display("Analytic and serial references passed for eight rows.");
