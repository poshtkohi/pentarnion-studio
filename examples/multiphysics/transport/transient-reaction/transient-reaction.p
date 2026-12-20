% A spatially uniform concentration starts at 1. The source is t-u in SI.
% No material crosses the outer boundary, so the exact field is t-1+2*exp(-t).
record grid=cadmesh(cadrectangle(0,0,1,1),0.3);
record m=mpmodel("A time-dependent reaction");
m=mpcomponent(m,"film",grid);
m=mpselect(m,"inside","region");
m=mpmaterial(m,"sample","inside");
m=mpfield(m,"u","equation",options(unit="mol/m^3",source_unit="mol/(m^3*s)",
    initial=1,capacity=1,capacity_unit="1"));
m=mpequation(m,"u",options(diffusion="0.1",source="t-u"));

record first=mpsolve(mpstudy(m,"u",options(type="transient",end_time=1,
    step=0.1,method="backward_euler")));
record second=mpsolve(mpstudy(m,"u",options(type="transient",end_time=1,
    step=0.1,method="bdf2")));
record fine=mpsolve(mpstudy(m,"u",options(type="transient",end_time=1,
    step=0.05,method="bdf2")));
matrix t1=first.times;
matrix t2=fine.times;
% For one cubic metre the integrated amount equals the numerical concentration.
matrix be=first.stored;
matrix bdf=second.stored;
matrix refined=fine.stored;
matrix exact=t2-1+2*exp(-t2);
matrix exact_coarse=t1-1+2*exp(-t1);
matrix be_error=abs(be-exact_coarse);
matrix bdf_error=abs(bdf-exact_coarse);
matrix refined_error=abs(refined-exact);
real ratio=bdf_error(11)/refined_error(21);
assert(be_error(11)>bdf_error(11) && ratio>3 && ratio<6);
assert(refined_error(21)<0.002 && abs(fine.balance)<1e-9);
display("Final absolute errors for BE, BDF2 and refined BDF2",be_error(11),bdf_error(11),refined_error(21));
display("BDF2 error ratio after halving the step",ratio);

figure(1);
clf();
subplot(1,2,1);
plotstyle(options(context_visible=false,line_width=2));
plot(t2,exact);
hold("on");
plot(t1,be);
plot(t1,bdf);
hold("off");
legend("Exact","BE","BDF2",options(location="northeast",font_size=10));
xlabel("Time (s)");
ylabel("Concentration (mol/m^3)");
title("Time-dependent reaction");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(t1,be_error);
hold("on");
plot(t1,bdf_error);
plot(t2,refined_error);
hold("off");
legend("BE 0.1 s","BDF2 0.1 s","BDF2 0.05 s",options(location="northwest",columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Absolute error (mol/m^3)");
title("Effect of step size");
