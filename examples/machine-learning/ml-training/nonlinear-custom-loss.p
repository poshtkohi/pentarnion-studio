% Compose ordinary typed helpers into a model with a frozen scalar offset.
function mltensor feature(mltensor x,mltensor gain,mltensor offset) {
    return mltanh(mladd(mlmul(x,gain),offset));
}
function mltensor nonlinear(mltensor x,mltensor gain,mltensor offset) {
    return feature(x,gain,offset);
}
function mltensor prediction_loss(mltensor prediction,mltensor target) {
    mltensor residual=mlsub(prediction,target);
    return mlmean(mlmul(residual,residual));
}
% The manual objective receives named parameters and batch tensors, not predictions.
function mltensor objective(mltensor gain,mltensor x,mltensor target,mltensor offset) {
    return prediction_loss(nonlinear(x,gain,offset),target);
}

string device=mldevices().auto_device;
mltensor x=mltensor([-1.0;-.5;0;.5;1.0],options(device=device,dtype="float64"));
mltensor offset=mltensor(.15,options(device=device,dtype="float64"));
mltensor target=mltanh(mladd(mlscale(x,1.4),offset));
mltensor gain=mltensor(.2,options(device=device,dtype="float64"));
record parameters=options(gain=gain);
record batch=options(x=x,target=target,offset=offset);
record gradient_result=mlvaluegrad(@objective,parameters,batch);
record first=mlstep(parameters,gradient_result.gradients,options(optimizer="adam",learning_rate=.13));
record next_gradient=mlvaluegrad(@objective,first.params,batch);
record second=mlstep(first.params,next_gradient.gradients,options(
    optimizer="adam",learning_rate=.13,state=first.state));

mlmodel initial=mlbuild(@nonlinear,options(x=mlinput_like(x,options(variable_batch=1)),
    gain=mlparameter(second.params.gain),offset=mlconstant(offset)));
record trained=mlfit(initial,options(x=x),target,options(epochs=30,batch_size=2,seed=12,
    shuffle=1,optimizer="adam",learning_rate=.13,loss=@prediction_loss));
mltensor prediction=mlpredict(trained.model,options(x=x));
real final_loss=mlhost(prediction_loss(prediction,target),"scalar");
assert(final_loss<mlhost(gradient_result.loss,"scalar")*.03 && trained.steps==90);

mlsave(trained.model,"nonlinear-custom-loss.model.json",options(overwrite=1));
mlmodel restored=mlload(@nonlinear,"nonlinear-custom-loss.model.json",options(device=device));
mltensor reloaded=mlpredict(restored,options(x=x));
assert(mlhost(mlmse(reloaded,prediction),"scalar")<1e-24);

display("Device",mlinfo(prediction).device);
display("Initial loss, loss after manual first step and final loss",
    mlhost(gradient_result.loss,"scalar"),mlhost(next_gradient.loss,"scalar"),final_loss);
display("First gradient for the shared gain",mlhost(gradient_result.gradients.gain,"scalar"));
