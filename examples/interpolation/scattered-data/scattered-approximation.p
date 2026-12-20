% Irregularly located observations, with an inverse-distance estimate.
matrix points=[0,0;2,0;0,2;2,2];
matrix values=[0;2;4;6];
matrix queries=[1,1;0,0];
matrix estimate=scatteredinterp(points,values,queries,"idw",options(power=2));
% All four distances to the center are equal. Exact samples are preserved.
assert(norm(estimate-[3;0],"fro")<1e-12);

% Gaussian radial-basis fitting supports exact and smoothed approximation.
% Zero smoothing reproduces the samples. Positive smoothing regularizes
% the fit and may change predictions even at the original sample sites.
matrix exact=scatteredinterp(points,values,points,"rbf",options(shape=1,smoothing=0));
assert(norm(exact-values,"fro")<1e-10);
matrix smoothed=scatteredinterp(points,values,points,"rbf",options(shape=1,smoothing=0.1));
assert(norm(smoothed-values,"fro")>1e-5);
display("Inverse-distance and smoothed radial-basis estimates",estimate,smoothed);
