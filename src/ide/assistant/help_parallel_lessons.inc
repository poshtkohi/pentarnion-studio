 {"PENTA-parallel","Parallel Computing","Built-in parallel computing guide",QStringLiteral(R"HELP(
Use the toolbox to run independent numerical cases, fill disjoint sections of an array, receive finished results, and resume long calculations. Begin with a serial case that you can check, then parallelize work whose inputs and outputs you can identify.

# Run A First Batch

This calculation sends the integers 1 through 4 to a square function. The scheduler can execute cases concurrently. Each result retains its input index.

```p
integer workers=2;
taskbatch<integer> squares=parmap(@(integer n)=>n*n,1:4,
    options(workers=workers));
assert(parcount(squares)==4 && parat(squares,3)==9);
record metrics=parbatchinfo(squares);
display(parvalues(squares));
display(metrics.workers_requested,metrics.workers_granted,metrics.workers_peak);
```

The values are 1, 4, 9, and 16 in input order. The last line reports the worker request, scheduler grant, and largest observed active worker count. A batch this small may show less overlap than the grant. Compare timing on a representative workload while checking that both runs compute the same results.

# Choose A Parallel Pattern

| Purpose | Workflow |
| --- | --- |
| Sweep parameters or write separate regions of a matrix | [Indexed Batches and Disjoint Loops](penta-help://topic/PENTA-parallel-indexed) |
| Inspect results during execution or run a separate Studio job | [Live Streams and Background Jobs](penta-help://topic/PENTA-parallel-live) |
| Preserve completed rows across runs | [Checkpoints and Reproducible Restarts](penta-help://topic/PENTA-parallel-checkpoint) |
| Sum results or multiply algebra elements with a specified grouping | [Reductions, Scans, and Product Order](penta-help://topic/PENTA-parallel-reduction) |

# Understand Worker Counts

The workers option requests a maximum for the operation. Hardware, process affinity, resource quotas, a parent task group, and the amount of ready work can limit the grant or active count. With a workload that includes native solvers, scheduling language tasks and admitting native work can impose separate caps. Use parbatchinfo or parstreaminfo for the operation, and parallel_info for the current scheduler and native allowance.

Use parlimits() to inspect execution budgets when a calculation stops early. Set the row count, number of admitted tasks, language operations, and native solves independently when increasing the workload.

See examples/parallel-computing/parallel-programming and docs/parallel-programming.md.
)HELP")},
 {"PENTA-parallel-indexed","Indexed Batches and Disjoint Loops","Built-in parallel computing guide",QStringLiteral(R"HELP(
Use parmap for one typed result per input. Use parfor when each iteration should write a unique location in a preallocated array. A callback's parameter type must match the item supplied by the collection.

# Inspect A Failed Parameter Case

This batch evaluates the reciprocal for the integer cases −1, 0, and 1. It keeps the diagnostic for the invalid case while returning both valid results.

```p
function real reciprocal(integer divisor) {
    assert(divisor!=0,"A zero divisor has no reciprocal");
    return 1.0/divisor;
}
taskbatch<real> values=parmap(@reciprocal,-1:1,
    options(workers=2,error="collect"));
record zero_case=parstatus(values,2);
assert(zero_case.state=="failed");
display(parat(values,1),parat(values,3));
display(zero_case.error_code,zero_case.error_message);
```

The successful outputs are −1 and 1. Input index 2 corresponds to the value 0. Read parstatus for a failed row before trying to retrieve its value. The default stop policy ends a batch on a detected failure. Owner cancellation or an exhausted invocation budget can stop either mode.

# Fill Disjoint Rows

Preallocate a 6×5 matrix. Each parallel iteration writes columns 1, 3, and 5 of exactly one row. Untouched cells remain zero.

```p
matrix grid=zeros(6,5);
parfor (n=1:6,options(workers=2,grain=2)) {
    grid(n,1:2:5)=[n,n*n,2*n];
}
assert(grid(4,2)==0 && grid(4,3)==16 && grid(6,5)==12);
display(grid);
```

The checker requires an output whose write locations are disjoint across iterations. Keep input data separate from arrays written in the loop. Use parmap with error="collect" if you need partial results when individual cases fail.

# Choose The Input Layout and Schedule

- Use a range or vector for a scalar callback. With axis="rows", each callback receives one matrix row.
- Static scheduling partitions the inputs in advance. Dynamic scheduling assigns another block to a worker as it finishes. Guided scheduling makes blocks smaller as the remaining work shrinks.
- The grain option sets the block size or minimum size according to the schedule. Small blocks can help uneven cases while increasing scheduling overhead. Check results as well as timing after changing it.
- parat preserves the callback result type. parvalues converts compatible scalar outputs into a matrix. Use parvalues_exact when large integers must remain exact.

See examples/parallel-computing/parallel-programming/disjoint-tiles.pw and examples/parallel-computing/parallel-pentarnion-coefficient-search/search.p.
)HELP")},
 {"PENTA-parallel-live","Live Streams and Background Jobs","Built-in parallel computing guide",QStringLiteral(R"HELP(
Use a stream when you want to process results as workers finish. Use a background job when Studio should own a separate calculation and let you monitor it independently.

# Receive Results As They Finish

The stream below squares four integers. The main script writes each result to its input position, so the final array is reproducible even when completion order varies.

```p
stream<integer> results=parmap_async(@(integer n)=>n*n,1:4,
    options(workers=2,queue=2));
matrix ordered_values=zeros(1,4);
integer seen=0;
while (true) {
    record item=parreceive(results,options(timeout=10));
    if (item.state=="exhausted") {break;}
    assert(item.state=="succeeded",item.error_message);
    ordered_values(item.row)=item.value;
    seen=seen+1;
    display(item.row,item.value);
}
parclose(results);
assert(seen==4 && ordered_values(4)==16);
display(ordered_values);
```

Each success provides a row index and a typed value. A timeout limits a receive attempt. Exhaustion means the stream has no further results. Queue capacity limits unread results, so continue receiving or close the stream when you are finished. Closing discards unread results and cancels unfinished work. With ordered=1 the stream delivers results in input order while workers still run concurrently.

Inspect parstreaminfo for received rows, queue capacity and high-water mark, worker activity, and any restored count. Handle failed and cancelled rows explicitly when using error="collect".

# Submit A Session-Owned Job

This small example calls await so the result is easy to verify. In Studio, omit the await line when you want the job to continue after the command returns. The Background Jobs panel displays live state and supports cancellation.

```p
function integer square(integer n) {return n*n;}
job<integer> case_job=background(@square,9);
integer result=await(case_job);
assert(result==81);
display(taskinfo(case_job));
```

For a set of related tasks within a script, use taskgroup with spawn and await. The taskgroup joins its children when the group exits. For a communicating task, choose the typed synchronization tool that protects its resource. Release a held guard before awaiting another task or performing a blocking communication operation.

See examples/parallel-computing/parallel-programming/background-owner.pw and examples/parallel-computing/structured-parallel-research/bounded-measurement-pipeline.pw.
)HELP")},
 {"PENTA-parallel-checkpoint","Checkpoints and Reproducible Restarts","Built-in parallel computing guide",QStringLiteral(R"HELP(
Use a checkpoint for independent, replay-safe work whose completed results should survive a restart. Keep the callback independent of mutable external data and put downstream writes in the owning script.

# Save and Reuse An Exact Batch

Save this code as a script in a writable project. Run it twice from the same project directory. This creates help-rational-batch.json and computes the exact fraction \(n/(2n+1)\) for six inputs.

```p
function rational exact_result(integer n) {
    return rational(n)/rational(2*n+1);
}
taskbatch<rational> saved=parcheckpoint(@exact_result,1:6,
    "help-rational-batch.json",options(workers=2,grain=1,seed=39));
assert(parat(saved,5)==rational("5/11"));
display(parat(saved,5));
```

Both runs display \(5/11\) for input row 5. The first creates the checkpoint. A compatible later run reuses its completed rows and computes missing rows. Choose a new filename after changing the checked callback, inputs, seed, algebra, or another recorded scientific dependency. An incompatible checkpoint stays on disk.

# Use Checkpoints For Live Results

With parmap_async, set checkpoint to a JSON filename and checkpoint_every to the desired commit interval for consumed successes. Keep the manifest and its corresponding .rows directory together. On a compatible restart, the stream skips committed row indices. Read the restored field in parstreaminfo to see how many rows were recovered.

The checkpoint records consumed successes in committed segments. Abrupt interruption can repeat a result that had been received but had yet to reach a committed segment. A completed row's stable input index can serve as the key for an idempotent downstream write. Failed rows can be retried on restart.

# Reproduce The Scientific Work

With a fixed seed, Studio assigns a row-specific random stream by original input index. That row's initial stream stays fixed under changes to worker count or scheduling. Keep the source, parameters, seed, input ordering, and algebra context together when comparing outputs.

See examples/parallel-computing/parallel-programming/checkpoint.pw and docs/parallel-programming.md.
)HELP")},
 {"PENTA-parallel-reduction","Reductions, Scans, and Product Order","Built-in parallel computing guide",QStringLiteral(R"HELP(
A fold combines a collection into a single value. A scan returns a result for each prefix. Choose a grouping that matches the arithmetic and the scientific model.

# Compare Two Pentarnion Product Groupings

This example maps three input indices to i, j, and ell. The batch retains that order. The two fold modes use the same operands and associate them differently.

```p
use_algebra("A_gamma",gamma=1);
function pentarnion basis_value(integer n) {
    if (n==1) {return i;}
    if (n==2) {return j;}
    return ell;
}
function pentarnion product(pentarnion a,pentarnion b) {
    return a*b;
}
taskbatch<pentarnion> entries=parmap(@basis_value,1:3);
pentarnion unit=1;
pentarnion left=parfold(@product,entries,unit,options(mode="ordered"));
pentarnion tree=parfold(@product,entries,unit,options(mode="fixed_tree"));
assert(norm2(left-(i*j)*ell)<1e-20);
assert(norm2(tree-i*(j*ell))<1e-20);
assert(norm2(left-tree)>0);
display(left,tree);
```

The ordered fold computes \((ij)\ell\). The tree pairs \(1\) with \(i\) and \(j\) with \(\ell\), giving \(i(j\ell)\). Those results differ at this gamma. This grouping choice is part of the model.

| Mode | Grouping |
| --- | --- |
| ordered | Begin with the initial value on the left and combine subsequent entries in input order. |
| ordered_right | Begin with the initial value on the right and associate from that end. |
| fixed_tree | Pair adjacent leaves, placing the initial value first and carrying unpaired leaves forward. |
| fast | With reorder=1, permit regrouping and permutation in completion order. |

Floating-point sums can round differently after a change of grouping. Use the fast contract only when both regrouping and permutation agree with the calculation you intend.

# Compute Prefix Sums

The inclusive scan of the first four squares returns 1, 5, 14, and 30.

```p
function integer add(integer a,integer b) {return a+b;}
taskbatch<integer> squares=parmap(@(integer n)=>n*n,1:4);
matrix prefixes=parscan(@add,squares,0,options(mode="inclusive"));
assert(prefixes(1)==1 && prefixes(4)==30);
display(prefixes);
```

An exclusive scan prefixes each entry with the result before that entry. An associative scan may use parallel block summaries while preserving operand order. Request associative=1 only for a reducer whose associativity and purity you have checked.

See examples/parallel-computing/structured-parallel-research/precision-and-ordered-folds.pw and examples/parallel-computing/parallel-programming/disjoint-tiles.pw.
)HELP")},
