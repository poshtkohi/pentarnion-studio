% Ordinary typed Studio function with one variable batch input and two named weights.
function mltensor affine(mltensor x,mltensor w,mltensor bias) {
    return mladd(mlmatmul(x,w),bias);
}

% Use "cpu", "cuda:0" or "auto". All input tensors and parameters share this device.
string device=mldevices().auto_device;
rng(42);
matrix observations=[-1.0;-.75;-.5;0;.5;.75;1.0]+.05*(rand(7,1)-.5);
mltensor x=mltensor(observations,options(device=device,dtype="float64"));
mltensor y=mltensor(2*observations-.5,options(device=device,dtype="float64"));
mltensor w0=mltensor([0.0],options(device=device,dtype="float64"));
mltensor b0=mltensor(0.0,options(device=device,dtype="float64"));

mlmodel initial=mlbuild(@affine,options(x=mlinput_like(x,options(variable_batch=1)),
    w=mlparameter(w0),bias=mlparameter(b0)));
mltensor prediction0=mlpredict(initial,options(x=x));
real loss0=mlhost(mlmse(prediction0,y),"scalar");

% Batch size three gives batches of 3, 3 and 1. Seed determines the shuffled order.
mltensor held_x=mltensor([-.125;.125],options(device=device,dtype="float64"));
mltensor held_y=mltensor([-.75;-.25],options(device=device,dtype="float64"));
record trained=mlfit(initial,options(x=x),y,options(epochs=55,batch_size=3,seed=123,shuffle=1,
    optimizer="sgd",learning_rate=.12,loss="mse",validation_inputs=options(x=held_x),validation_targets=held_y));
assert(trained.steps==165 && trained.final_loss<1e-7 && trained.validation_loss<1e-7);

mltensor prediction=mlpredict(trained.model,options(x=x));
record unchanged=mlparams(initial);
assert(mlhost(mlsum(unchanged.w),"scalar")==0 && mlhost(unchanged.bias,"scalar")==0);
mlsave(trained.model,"affine-regression.model.json",options(overwrite=1));
mlmodel restored=mlload(@affine,"affine-regression.model.json",options(device="cpu"));
mltensor cpu_prediction=mlpredict(restored,options(x=mlto(x,"cpu")));
assert(mlhost(mlmse(cpu_prediction,mlto(prediction,"cpu")),"scalar")<1e-24);

display("Training device",mlinfo(prediction).device);
display("Initial and final squared error",loss0,trained.final_loss);
display("Validation squared error",trained.validation_loss);
display("Completed gradient steps",trained.steps);
