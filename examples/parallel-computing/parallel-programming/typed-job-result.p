% Leave this worksheet open until the job finishes, then save it.
% The job's result contains an exact fraction and a multiprecision number.
function record precise_example() {
    return options(exact=rational("5/17"), fine=mpreal("1.000000000000000000000000001",80));
}
precision_job=background(@precise_example);
record precision_result=await(precision_job);
assert(precision_result.exact==rational("5/17"));
assert(precision_result.fine>mpreal("1",80));
display(precision_result);