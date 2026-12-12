% Fit the bracketing coefficient of an ordered Pentarnion field.
use_algebra("A_gamma",gamma=1);

function mltensor bracket_field(mltensor x,mltensor a,mltensor theta) {
    mltensor left=mlalgmul(mlalgmul(a,x),x);
    mltensor right=mlalgmul(a,mlalgmul(x,x));
    return right+mlscale(theta,left-right);
}

function mltensor selected_coordinate(mltensor theta,mltensor a,mltensor x,mltensor mask) {
    return mlsum(mlmul(mlcoords(bracket_field(x,a,theta)),mask));
}

string study_device="cpu";
string study_dtype="float64";
real exact_tol=1e-12;
if (study_dtype=="float32") { exact_tol=2e-6; }

% Generate targets independently with Studio's native Pentarnion multiplication.
pentarnion a_native=i;
tensor<pentarnion,6> training_inputs=tensor(j,[6]);
training_inputs(2)=2*j+k;
training_inputs(3)=-j+ell;
training_inputs(4)=i+2*j;
training_inputs(5)=1+j-k;
training_inputs(6)=-i+j+2*ell;
tensor<pentarnion,6> training_targets=tensor(0*j,[6]);
real known_theta=0.35;
for (sample=1:6) {
    pentarnion x_sample=training_inputs(sample);
    pentarnion native_left=(a_native*x_sample)*x_sample;
    pentarnion native_right=a_native*(x_sample*x_sample);
    training_targets(sample)=native_right+known_theta*(native_left-native_right);
}
pentarnion held_input=0.3+i+1.4*j+0.5*k-0.2*ell;
pentarnion held_left=(a_native*held_input)*held_input;
pentarnion held_right=a_native*(held_input*held_input);
pentarnion held_target=held_right+known_theta*(held_left-held_right);
tensor<pentarnion,1> held_inputs=tensor(held_input,[1]);
tensor<pentarnion,1> held_targets=tensor(held_target,[1]);

mltensor x=mltensor(training_inputs,options(device=study_device,dtype="float64"));
mltensor y=mltensor(training_targets,options(device=study_device,dtype="float64"));
mltensor a=mltensor(a_native,options(device=study_device,dtype="float64"));
mltensor theta0=mltensor(0.0,options(device=study_device,dtype="float64"));
mltensor held=mltensor(held_inputs,options(device=study_device,dtype="float64"));
mltensor wanted=mltensor(held_targets,options(device=study_device,dtype="float64"));
mlmodel model=mlbuild(@bracket_field,options(x=mlinput_like(x,options(variable_batch=1)),
    a=mlconstant(a),theta=mlparameter(theta0)));

% Exact hand calculation at a=i, x=j: left=(k-ell)/2, right=-i.
mltensor j_input=mltensor(j,options(device=study_device,dtype="float64"));
mltensor ordered_left=mlalgmul(mlalgmul(a,j_input),j_input);
mltensor ordered_right=mlalgmul(a,mlalgmul(j_input,j_input));
tensor left_coords=mlhost(mlcoords(ordered_left),"tensor");
tensor right_coords=mlhost(mlcoords(ordered_right),"tensor");
assert(abs(left_coords(1))<exact_tol && abs(left_coords(2))<exact_tol && abs(left_coords(3))<exact_tol);
assert(abs(left_coords(4)-0.5)<exact_tol && abs(left_coords(5)+0.5)<exact_tol);
assert(abs(right_coords(1))<exact_tol && abs(right_coords(2)+1)<exact_tol && abs(right_coords(3))<exact_tol);
assert(abs(right_coords(4))<exact_tol && abs(right_coords(5))<exact_tol);
tensor diff_coords=mlhost(mlcoords(ordered_left-ordered_right),"tensor");
assert(abs(diff_coords(1))<exact_tol && abs(diff_coords(2)-1)<exact_tol && abs(diff_coords(3))<exact_tol);
assert(abs(diff_coords(4)-0.5)<exact_tol && abs(diff_coords(5)+0.5)<exact_tol);

mltensor mask=mltensor(tensor([0,1,0,0,0],[5]),options(device=study_device,dtype="float64"));
record oracle=mlvaluegrad(@selected_coordinate,options(theta=theta0),options(a=a,x=j_input,mask=mask));
real oracle_gradient=mlhost(oracle.gradients.theta,"scalar");
assert(oracle.used.theta==1 && abs(oracle_gradient-1)<exact_tol);

record fit_result=mlfit(model,options(x=x),y,options(epochs=90,batch_size=6,shuffle=0,seed=17,
    optimizer="sgd",learning_rate=0.12,loss="coordinate_mse",
    validation_inputs=options(x=held),validation_targets=wanted));
record fitted=mlparams(fit_result.model);
real estimate=mlhost(fitted.theta,"scalar");
assert(abs(estimate-known_theta)<5e-6);
mltensor predicted=mlpredict(fit_result.model,options(x=held));
assert(mlinfo(predicted).device==study_device);
real held_loss=mlhost(coordinate_mse(predicted,wanted),"scalar");
assert(held_loss<1e-10);

% Use an isolated working directory when running this script repeatedly.
mlsave(fit_result.model,"bracket-field.model.json",options(overwrite=1));
mlmodel restored=mlload(@bracket_field,"bracket-field.model.json",options(device=study_device,schema=model));
mltensor restored_predictions=mlpredict(restored,options(x=held));
assert(mlhost(coordinate_mse(predicted,restored_predictions),"scalar")<1e-24);
record restored_params=mlparams(restored);
record restored_gradient=mlvaluegrad(@selected_coordinate,options(theta=restored_params.theta),
    options(a=a,x=j_input,mask=mask));
assert(abs(mlhost(restored_gradient.gradients.theta,"scalar")-1)<exact_tol);

display(estimate);
display(held_loss);
display(oracle_gradient);
