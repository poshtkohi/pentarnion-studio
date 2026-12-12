% Evaluate candidate scores while protecting the current minimum.
function integer update_best(guard lease,shared<real> best_score,real score) {
    if (score < shared_get(best_score,lease)) {
        shared_set(best_score,lease,score);
        return 1;
    }
    return 0;
}

function real score_candidate(real candidate) {
    return (candidate-2.0)^2;
}

function real evaluate_candidate(real candidate,semaphore slots,atomic progress,mutex gate,shared<real> best_score) {
    real score=with_permit(slots,@score_candidate,candidate);
    with_lock(gate,@update_best,best_score,score);
    atomic_fetch_add(progress,1);
    return score;
}

function real read_best(guard lease,shared<real> best_score) {
    return shared_get(best_score,lease);
}

mutex gate=mutex();
shared<real> best_score=shared(gate,100.0);
atomic progress=atomic(0);
semaphore slots=semaphore(1);
taskgroup {
    future<real> alpha=spawn(@evaluate_candidate,1.0,slots,progress,gate,best_score);
    future<real> beta=spawn(@evaluate_candidate,2.0,slots,progress,gate,best_score);
    future<real> delta=spawn(@evaluate_candidate,3.0,slots,progress,gate,best_score);
    await_all(alpha,beta,delta);
}
real minimum=with_lock(gate,@read_best,best_score);
assert(minimum==0.0 && atomic_load(progress)==3);
display("Best score and number evaluated",minimum,atomic_load(progress));
