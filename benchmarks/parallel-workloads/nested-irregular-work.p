% B3: schedule uneven outer cases, each with an uneven three-way decomposition.
function real partial_value(integer part_index,integer case_index) {
    integer iterations=6*case_index*part_index;
    real coefficient=0.05+0.001*part_index+0.0001*case_index;
    real position=0.125;
    for (step_index=1:iterations) { position=(position+coefficient)/(1.0+position*position); }
    return position;
}

function real serial_case(integer case_index) {
    return (partial_value(1,case_index)+partial_value(2,case_index))+partial_value(3,case_index);
}

function real nested_case(integer case_index) {
    taskbatch<real> parts=parmap(@(integer part_index)=>partial_value(part_index,case_index),1:3,
        options(schedule="dynamic",grain=1));
    return (parat(parts,1)+parat(parts,2))+parat(parts,3);
}

integer benchmark_workers=0;
string benchmark_schedule="guided";
integer count_cases=12;
assert(serial_case(1)>0);
matrix results=zeros(count_cases,1);
if (benchmark_workers>0) { threads(benchmark_workers); }
tic;
if (benchmark_workers==0) {
    for (idx=1:count_cases) { results(idx)=serial_case(idx); }
} else {
    taskbatch<real> outer=parmap(@nested_case,1:count_cases,
        options(workers=benchmark_workers,schedule=benchmark_schedule,grain=1));
    results=parvalues(outer);
}
real elapsed=toc();
display("TIME nested",elapsed);
if (benchmark_workers>0) {
    record state=parallel_info();
    display("ACTIVITY",state.scheduler_capacity,state.scheduler_peak);
} else { display("ACTIVITY",0,0); }
for (idx=1:count_cases) { display("RESULT nested",idx,results(idx)); }
