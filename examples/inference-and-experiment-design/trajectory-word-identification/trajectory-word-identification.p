% Bracketed dual-number words
% Use p=x+y*eps, eps²=0, and the words (one*one)*one and eps*(p*one). At each observation the multiplication table produces the scalar and infinitesimal component of each word. The first two trajectories train the coefficients and the third is held out.

algebra Dual = builtin_algebra("dual");
matrix samples = [1,0,0,1,-1;
                  1,0.25,0,1.5,-1.9375;
                  1,0.75,0,2.5,-4.9375;
                  1,1,0,3,-7;
                  2,0,0,2,-2;
                  2,0.25,0,2.5,-3.6875;
                  2,0.75,0,3.5,-8.1875;
                  2,1,0,4,-11;
                  3,0,1,3,-3;
                  3,0.25,1,3.5,-5.4375;
                  3,0.75,1,4.5,-11.4375;
                  3,1,1,5,-15];

matrix dictionary = zeros(24,2);
for (sample=1:12) {
    element<Dual> state = samples(sample,4)*Dual.one + samples(sample,5)*Dual.eps;
    element<Dual> unit_word = (Dual.one*Dual.one)*Dual.one;
    element<Dual> state_word = Dual.eps*(state*Dual.one);
    dictionary(2*sample-1,1) = coeff(unit_word,0);
    dictionary(2*sample,1) = coeff(unit_word,1);
    dictionary(2*sample-1,2) = coeff(state_word,0);
    dictionary(2*sample,2) = coeff(state_word,1);
}

% Fit observed increments
% The planted field is 2*(one*one)*one−3*eps*(p*one). The composite trapezoid is exact for the linear-in-time word samples along these trajectories. The holdout reports the residual of integrated words on a previously unused path.

record identified = wordfit(samples,dictionary,options(window=2,fit_tolerance=1e-10));
assert(identified.status == "fitted_full_rank");
assert(abs(identified.coefficients(1)-2)<1e-11 && abs(identified.coefficients(2)+3)<1e-11);
assert(identified.training_trajectories==2 && identified.heldout_trajectories==1);
assert(identified.heldout_compatible==1);
display("Coefficients from the two training paths:",identified.coefficients);
display("Held-out increment RMS:",identified.heldout_rms);

% Holdout sensitivity and duplicate words
% Perturb one observation on the held-out path and recheck the increment residual. Duplicate the unit word to expose a rank deficiency. The two unit coefficients can only be identified through their sum.

matrix perturbed = samples;
perturbed(12,5) = perturbed(12,5)+0.5;
record challenged = wordfit(perturbed,dictionary,options(window=2,fit_tolerance=1e-3));
assert(challenged.training_compatible==1 && challenged.heldout_compatible==0);

matrix redundant = [dictionary(:,1),dictionary(:,2),dictionary(:,1)];
record projected = wordfit(samples,redundant,options(window=2,structural_rank=2));
assert(projected.rank==2 && projected.status=="projection_only");
assert(abs(projected.coefficients(1)+projected.coefficients(3)-2)<1e-11);
display("Duplicate words give an identified projection:",projected.status);
display("Perturbed hold-out relative residual:",challenged.heldout_relative_residual);
