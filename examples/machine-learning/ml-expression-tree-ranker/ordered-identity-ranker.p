% Train and rank with the optional ML toolbox. Set target="quaternion" to run
% the Hamilton control or device="cuda:0" to require a CUDA device.
string target="A_gamma_v1";
string device="cpu";
rng(1907);

function mltensor compose_tree(mltensor leaf_state,mltensor state,mltensor left_plan,mltensor right_plan,
    mltensor branches,mltensor wl,mltensor wr,mltensor bias) {
    mltensor left_child=mlpagematmul(left_plan,state);
    mltensor right_child=mlpagematmul(right_plan,state);
    mltensor joined=mlpagematmul(left_child,wl)+mlpagematmul(right_child,wr)+bias;
    return leaf_state+mlmul(branches,mltanh(joined));
}
function mltensor ordered_score(mltensor tokens,mltensor left_plan,mltensor right_plan,mltensor branches,
    mltensor roots,mltensor embedding,mltensor wl,mltensor wr,mltensor bias,mltensor projection,mltensor intercept) {
    mltensor leaf_state=mlpagematmul(tokens,embedding);
    mltensor level1=compose_tree(leaf_state,leaf_state,left_plan,right_plan,branches,wl,wr,bias);
    mltensor level2=compose_tree(leaf_state,level1,left_plan,right_plan,branches,wl,wr,bias);
    mltensor level3=compose_tree(leaf_state,level2,left_plan,right_plan,branches,wl,wr,bias);
    mltensor level4=compose_tree(leaf_state,level3,left_plan,right_plan,branches,wl,wr,bias);
    mltensor residual=mlpagematmul(mlpagematmul(roots,level4),projection);
    return intercept-mlmul(residual,residual);
}

record training=ranker_data(target,"training");
record heldout=ranker_data(target,"heldout");
record train_plan=mltreeplan(training.kind,training.left,training.right,training.token,training.offsets,
    training.roots,training.coefficients,training.term_offsets,options(vocabulary=3,width=64,depth=4));
record held_plan=mltreeplan(heldout.kind,heldout.left,heldout.right,heldout.token,heldout.offsets,
    heldout.roots,heldout.coefficients,heldout.term_offsets,options(vocabulary=3,width=64,depth=4));

mltensor tokens=mltensor(train_plan.tokens,options(device=device,dtype="float64"));
mltensor lplan=mltensor(train_plan.left,options(device=device,dtype="float64"));
mltensor rplan=mltensor(train_plan.right,options(device=device,dtype="float64"));
mltensor branches=mltensor(train_plan.branches,options(device=device,dtype="float64"));
mltensor roots=mltensor(train_plan.roots,options(device=device,dtype="float64"));
mltensor label_batch=mlreshape(mltensor(training.labels,options(device=device,dtype="float64")),[training.samples,1,1]);

record train_inputs=options(tokens=tokens,left_plan=lplan,right_plan=rplan,branches=branches,roots=roots);
record held_inputs=options(
    tokens=mltensor(held_plan.tokens,options(device=device,dtype="float64")),
    left_plan=mltensor(held_plan.left,options(device=device,dtype="float64")),
    right_plan=mltensor(held_plan.right,options(device=device,dtype="float64")),
    branches=mltensor(held_plan.branches,options(device=device,dtype="float64")),
    roots=mltensor(held_plan.roots,options(device=device,dtype="float64")));

mlmodel start_model=mlbuild(@ordered_score,options(
    tokens=mlinput_like(tokens),left_plan=mlinput_like(lplan),right_plan=mlinput_like(rplan),
    branches=mlinput_like(branches),roots=mlinput_like(roots),
    embedding=mlparameter(mltensor(0.2*randn(3,5),options(device=device,dtype="float64"))),
    wl=mlparameter(mltensor(0.25*randn(5,5),options(device=device,dtype="float64"))),
    wr=mlparameter(mltensor(0.25*randn(5,5),options(device=device,dtype="float64"))),
    bias=mlparameter(mltensor(0.1*randn(1,5),options(device=device,dtype="float64"))),
    projection=mlparameter(mltensor(0.25*randn(5,1),options(device=device,dtype="float64"))),
    intercept=mlparameter(mltensor(0.0,options(device=device,dtype="float64")))),options(context=training.context));
record fitted=mlfit(start_model,train_inputs,label_batch,options(loss="bce_logits",metric="loss",epochs=48,
    batch_size=5,optimizer="adam",learning_rate=0.025,seed=1907,shuffle=1));

mltensor predicted=mlpredict(fitted.model,held_inputs);
mlsave(fitted.model,"tree-ranker.model.json",options(overwrite=1));
mlmodel restored=mlload(@ordered_score,"tree-ranker.model.json",options(schema=start_model,device=device));
assert(mlcontext(restored)==training.context && training.context==heldout.context);
mltensor reloaded=mlpredict(restored,held_inputs);
assert(mlhost(mlmse(predicted,reloaded),"scalar")<1e-22);
matrix scores=mlhost(mlreshape(reloaded,[heldout.samples,1]),"matrix");

record comparison=ranker_compare(target,scores,3,"tree-ranker.results.json");
identity_save(comparison.selected,"ranked.evidence.json");
display("Algebra and device",target,mlinfo(predicted).device);
display("Train loss",fitted.final_loss);
display("Baseline proven, disproved, unresolved, work, seconds",
    comparison.baseline.proven,comparison.baseline.disproved,comparison.baseline.unresolved,
    comparison.baseline.work,comparison.baseline.seconds);
display("Model proven, disproved, unresolved, work, seconds",
    comparison.model.proven,comparison.model.disproved,comparison.model.unresolved,
    comparison.model.work,comparison.model.seconds);
display("Portable evidence",comparison.selected.claim_id,comparison.selected.status);

