% Summarise five equally weighted observations and compare exact answers.
matrix observations=[1,2,3,4,5];
real sample_variance=variance(observations);
real population_variance=variance(observations,1);
real sample_sd=stddev(observations);
assert(abs(sample_variance-2.5)<1e-12);
assert(abs(population_variance-2)<1e-12);
assert(abs(sample_sd-sqrt(2.5))<1e-12);
matrix quartiles=quantile(observations,[0,0.25,0.5,0.75,1]);
assert(norm(quartiles-[1,2,3,4,5])<1e-12);

% Covariance treats rows as observations and columns as variables.
matrix paired=[1,2;2,4;3,6];
matrix observed_covariance=covariance(paired);
assert(norm(observed_covariance-[1,2;2,4],"fro")<1e-12);

% Histogram bins are left-closed/right-open, except the last right edge.
record bins=histogram(observations,[0,2,4,6]);
assert(bins.counts(1)==1 && bins.counts(2)==2 && bins.counts(3)==2);
assert(bins.included==5 && bins.excluded==0);
assert(abs(2*bins.density(1)+2*bins.density(2)+2*bins.density(3)-1)<1e-12);
display("Sample variance and SD:",sample_variance,sample_sd);
display("Population variance:",population_variance);
display("Quartiles:",quartiles);
display("Covariance matrix:",observed_covariance);
display("Histogram counts and densities:",bins.counts,bins.density);