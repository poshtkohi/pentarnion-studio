% Send samples through a capacity-one channel and summarize them on one worker.
threads(1);

function void produce_samples(channel<real> samples) {
    for (idx=1:4) {
        real sample=idx*0.5;
        assert(send(samples,sample,options(timeout=4))=="success");
    }
    close_channel(samples);
}

function real sum_samples(channel<real> samples) {
    real total=0.0;
    record packet=receive(samples,options(timeout=4));
    while (packet.obtained) {
        total=total+packet.value;
        packet=receive(samples,options(timeout=4));
    }
    assert(packet.state=="closed");
    return total;
}

channel<real> samples=channel(1,0.0);
taskgroup {
    future<void> producer=spawn(@produce_samples,samples);
    future<real> consumer=spawn(@sum_samples,samples);
    real measured_sum=await(consumer);
    await(producer);
    assert(measured_sum==5.0);
    display("Sum of measurements",measured_sum);
}
threads(0);
