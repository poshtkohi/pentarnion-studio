% Native distribution functions evaluate supplied, real-valued parameters.
assert(abs(distpdf("normal",0)-0.3989422804014327)<1e-12);
assert(abs(distcdf("normal",0)-0.5)<1e-12);
matrix probabilities=[0.025,0.5,0.975];
matrix student_quantiles=distinv("student_t",probabilities,options(df=5));
matrix recovered=distcdf("student_t",student_quantiles,options(df=5));
assert(norm(recovered-probabilities)<1e-9);
assert(abs(student_quantiles(1)+student_quantiles(3))<1e-9);

% Discrete CDFs floor the argument. Discrete PMFs vanish at nonintegers.
assert(abs(distcdf("poisson",2.8,options(lambda=2))-5*exp(-2))<1e-12);
assert(distpdf("poisson",2.5,options(lambda=2))==0);
assert(distinv("poisson",0.5,options(lambda=2))==2);

% A recorded seed permits the same build to reproduce its random stream.
record draws1=distrand("normal",1,8,options(location=2,scale=0.5,seed=2026));
record draws2=distrand("normal",1,8,options(location=2,scale=0.5,seed=2026));
assert(draws1.seed==2026 && draws2.seed==2026);
assert(norm(draws1.values-draws2.values)==0);
display("Student-t quantiles (5 degrees of freedom):",student_quantiles);
display("Recorded seed and reproducible draws:",draws1.seed,draws1.values);