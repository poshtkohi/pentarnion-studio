use_algebra("A_gamma", gamma=1);
syms t s x y z w real;
pentarnion p = s+x*i+y*j+z*k+w*ell;
pentarnion A = 1/3-i/2+j/4;
pentarnion B = 1/5+i+j/3;
pentarnion C = 2*i-j+k/2+ell/3;
F = A+B*p+2*((C*p)*p)-3*(C*(p*p))+5*((p*C)*p)-7*(p*(C*p))+11*((p*p)*C)-13*(p*(p*C));
display("Original ordered expression", symoriginal(F));
dense_model = symode(F,[s;x;y;z;w],t);
mathdisplay(dense_model);
mathdisplay(symjacobian(dense_model));
matrix at_unit = symnumeric(symcomponents(F),options(s=1,x=0,y=0,z=0,w=0));
matrix at_unit_reference = [8/15;-19/2;67/12;-5/2;-5/3];
for(index=1:5){assert(abs(at_unit(index)-at_unit_reference(index))<1e-12);}
pentarnion sample = 0.2+0.1*i-0.3*j+0.4*k-0.05*ell;
pentarnion sampled_field = symnumeric(F,options(s=0.2,x=0.1,y=-0.3,z=0.4,w=-0.05));
pentarnion evaluated = A+B*sample+2*((C*sample)*sample)-3*(C*(sample*sample))+5*((sample*C)*sample)-7*(sample*(C*sample))+11*((sample*sample)*C)-13*(sample*(sample*C));
assert(norm2(sampled_field-evaluated)<1e-24);

% Split-polar radii are positive and the two angles are on their principal branches.
radial_model = symode(2*p,[s;x;y;z;w],t);
split_chart = symcoords(radial_model,"splitpolar5");
split_model = symtransform(radial_model,split_chart);
mathdisplay(split_model);
radial_factor = exp(2*t);
chart_candidate = symexact([radial_factor;radial_factor;0;radial_factor;0]);
base_candidate = symexact([radial_factor;radial_factor;0;radial_factor;0]);
chart_residual = symresidual(split_model,chart_candidate);
mapped_residual = symresidual(radial_model,base_candidate);
mathdisplay(chart_residual);
mathdisplay(mapped_residual);
matrix checked_chart = symnumeric(chart_residual,options(t=0.25));
matrix checked_base = symnumeric(mapped_residual,options(t=0.25));
for(index=1:5){
    assert(abs(checked_chart(index))<1e-12);
    assert(abs(checked_base(index))<1e-12);
}

record simulation = symsolve(radial_model,[1;1;0;1;0],
    options(t0=0,t1=0.5,sample_step=0.05,method="bdf",rtol=1e-10,atol=1e-12));
real final_scalar = simulation.values(end,1);
assert(abs(final_scalar-exp(1))<1e-7);
figure(1,"Name","Ordered field and exact radial comparison");
subplot(1,2,1);
plot(simulation.t,simulation.values(:,1));
title("Numerical scalar component");
xlabel("Time");

subplot(1,2,2);
matrix exact_times = linspace(0,0.5,11);
matrix exact_values = exact_times;
for(index=1:11){exact_values(index)=exp(2*exact_times(index));}
plot(exact_times,exact_values);
title("Exact radial solution");
xlabel("Time");

algebra H = builtin_algebra("quaternion");
element<H> q;
difference = symcomponents((q*H.i)*H.j-q*(H.i*H.j));
assert(symzero(difference(1))=="proved" && symzero(difference(2))=="proved");
assert(symzero(difference(3))=="proved" && symzero(difference(4))=="proved");

record study = options(final_scalar=final_scalar,ordered_structure=symoriginal(F));
savearchive("ordered-chart-study.archive.json",study,
    options(name="Ordered quadratic field and split-polar chart",overwrite=1));
exportgraphics("ordered-chart-study.png",options(width_cm=16,height_cm=10,dpi=120,overwrite=1));
