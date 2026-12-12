% B8. An in-order scientific pipeline crosses three bounded channels.
function real simulate(real initial) {
    real state=initial;
    for (step=1:30) { state=(state+0.03)/(1.0+0.06*state*state); }
    return state;
}

function void produce(channel<real> outgoing,integer count) {
    for (sample=1:count) { assert(send(outgoing,sample/128.0,options(timeout=10))=="success"); }
    close_channel(outgoing);
}

function void simulate_stream(channel<real> incoming,channel<real> outgoing) {
    record packet=receive(incoming,options(timeout=10));
    while (packet.obtained) {
        assert(send(outgoing,simulate(packet.value),options(timeout=10))=="success");
        packet=receive(incoming,options(timeout=10));
    }
    assert(packet.state=="closed");
    close_channel(outgoing);
}

function void analyse_stream(channel<real> incoming,channel<real> outgoing) {
    record packet=receive(incoming,options(timeout=10));
    while (packet.obtained) {
        assert(send(outgoing,packet.value*packet.value,options(timeout=10))=="success");
        packet=receive(incoming,options(timeout=10));
    }
    assert(packet.state=="closed");
    close_channel(outgoing);
}

function record collect_stream(channel<real> incoming) {
    integer count=0;
    real accumulated=0.0;
    record packet=receive(incoming,options(timeout=10));
    while (packet.obtained) {
        count=count+1;
        accumulated=accumulated+packet.value;
        packet=receive(incoming,options(timeout=10));
    }
    assert(packet.state=="closed");
    return options(count=count,total=accumulated);
}

integer benchmark_workers=0;
integer cases=128;
real warm_up=simulate(0.5);
assert(warm_up>0);
real total=0.0;
integer count=0;
tic;
if (benchmark_workers==0) {
    for (idx=1:cases) {
        real output=simulate(idx/128.0);
        count=count+1;
        total=total+output*output;
    }
} else {
    threads(benchmark_workers);
    channel<real> samples=channel(4,0.0);
    channel<real> simulated=channel(4,0.0);
    channel<real> scored=channel(4,0.0);
    taskgroup {
        future<void> producer=spawn(@produce,samples,cases);
        future<void> simulator=spawn(@simulate_stream,samples,simulated);
        future<void> analyser=spawn(@analyse_stream,simulated,scored);
        future<record> collector=spawn(@collect_stream,scored);
        record summary=await(collector);
        await(analyser);
        await(simulator);
        await(producer);
        count=summary.count;
        total=summary.total;
    }
}
real measured=toc();
record activity=parallel_info();
assert(count==cases && total>0);
display("MEASURE",measured);
display("ACTIVITY",activity.scheduler_capacity,activity.scheduler_peak);
display("RESULT",count,total);
