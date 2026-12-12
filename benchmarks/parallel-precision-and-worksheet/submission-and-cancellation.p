% B9: submission, explicit adoption and cooperative cancellation.
function integer square(integer n) {return n*n;}
function integer wait_for_sample(channel<integer> signal,channel<integer> queue) {
    assert(send(signal,1)=="success");
    record item=receive(queue);
    if(item.obtained){return item.value;}
    return 0;
}
integer benchmark_workers=0;
if(benchmark_workers>0){threads(benchmark_workers);}
tic;
if(benchmark_workers==0) {
    integer result=square(13);
    display("B9RESULT",result);
} else {
    computation=background(@square,13);
    display("B9RESULT",await(computation));
}
display("B9TIME",toc());
if(benchmark_workers>0) {
    taskgroup {
        ready=channel(1,0);
        empty_queue=channel(1,0);
        parked=spawn(@wait_for_sample,ready,empty_queue);
        record handshake=receive(ready);
        assert(handshake.obtained);
        tic;
        assert(cancel(parked)==1);
    }
    display("B9CANCEL",toc());
}