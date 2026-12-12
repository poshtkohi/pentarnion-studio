% A condition wait releases the guard so the publisher can update the shared value.
threads(1);

function integer wait_for_value(guard lease,condition changed,shared<integer> ready_flag) {
    while (shared_get(ready_flag,lease)==0) {
        assert(condition_wait(changed,lease,options(timeout=4))=="success");
    }
    return shared_get(ready_flag,lease);
}

function void publish_value(guard lease,condition changed,shared<integer> ready_flag) {
    shared_set(ready_flag,lease,17);
    condition_notify(changed,1);
}

function integer consume_value(mutex gate,condition changed,shared<integer> ready_flag) {
    return with_lock(gate,@wait_for_value,changed,ready_flag);
}

function void publish_task(mutex gate,condition changed,shared<integer> ready_flag) {
    with_lock(gate,@publish_value,changed,ready_flag);
}

mutex gate=mutex();
condition changed=condition(gate);
shared<integer> ready_flag=shared(gate,0);
taskgroup {
    future<integer> consumer=spawn(@consume_value,gate,changed,ready_flag);
    future<void> producer=spawn(@publish_task,gate,changed,ready_flag);
    assert(await(consumer)==17);
    await(producer);
}

% All team ranks reach both phases, even when a single worker runs the callbacks.
function integer phase_member(integer ordinal,team phases) {
    integer phase_one=ordinal*2;
    assert(barrier(phases,options(timeout=4))=="success");
    integer phase_two=phase_one+1;
    assert(barrier(phases,options(timeout=4))=="success");
    return phase_two;
}
team phases=team(3);
taskbatch<integer> completed=team_run(phases,@(integer ordinal)=>phase_member(ordinal,phases),options(workers=1));
assert(parat(completed,1)==3 && parat(completed,2)==5 && parat(completed,3)==7);
display("Values after both team phases",parvalues(completed));
threads(0);
