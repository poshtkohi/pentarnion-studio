% Optional ML toolbox. Choose "cpu", "cuda:0", or "auto".
string requested_device = "auto";
record devices = mldevices();
display("Available devices and automatic choice", devices);

matrix observations = [2,-1,4;3,5,-2];
matrix weights = [7,1;2,3;-1,6];
mltensor data_device = mltensor(observations, options(device=requested_device,dtype="float64"));
mltensor weight_device = mltensor(weights, options(device=mlinfo(data_device).device,dtype="float64"));
mltensor predictions = mlmatmul(data_device,weight_device);
mlsync(predictions);
matrix predictions_cpu = mlhost(predictions);
assert(predictions_cpu(1,1)==8 && predictions_cpu(1,2)==23);
assert(predictions_cpu(2,1)==33 && predictions_cpu(2,2)==6);
display("Resident prediction tensor",mlinfo(predictions));
display("Predictions on the Studio host",predictions_cpu);

% A one-dimensional trailing bias broadcasts across both rows.
mltensor bias = mltensor(tensor([10,20],[2]),options(device=mlinfo(predictions).device));
mltensor shifted = mladd(predictions,bias);
real mean_prediction = mlhost(mlmean(shifted));
display("Mean after broadcasting the bias",mean_prediction);

% ML coordinates can be scaled while preserving the entry algebra.
algebra Q = builtin_algebra("quaternion");
tensor<Q,2> orientations = tensor(element(Q,[1,2,3,4]),[2]);
orientations(2) = element(Q,[5,6,7,8]);
mltensor orientations_device = mltensor(orientations,options(device=mlinfo(predictions).device));
tensor scaled = mlhost(mlscale(orientations_device,2));
assert(scaled(2)==element(Q,[10,12,14,16]));
display("Preserved algebra",mlinfo(orientations_device).algebra_hash);
display("Scaled quaternion coefficients",tensorvalues(scaled));
