% At each point dq/dt = i*q with q(0)=(1+x)*j. The sign of the
% k coordinate identifies the multiplication order because j*i = -k.
algebra H=builtin_algebra("quaternion");
record grid=cadmesh(cadrectangle(0,0,1,1),0.3);
record m=mpcomponent(mpmodel("Ordered quaternion reaction"),"sheet",grid);
m=mpunknown(m,"q0",options(initial=0,algebra="H"));
m=mpunknown(m,"qi",options(initial=0,algebra="H"));
m=mpunknown(m,"qj",options(initial="1+x",algebra="H"));
m=mpunknown(m,"qk",options(initial=0,algebra="H"));

% The four algebraic equations hold the left factor at i.
m=mpunknown(m,"a0",options(initial=0));
m=mpunknown(m,"ai",options(initial=1));
m=mpunknown(m,"aj",options(initial=0));
m=mpunknown(m,"ak",options(initial=0));
m=mpweak(m,"a0",options(value="a0"));
m=mpweak(m,"ai",options(value="ai-1"));
m=mpweak(m,"aj",options(value="aj"));
m=mpweak(m,"ak",options(value="ak"));

% Add the time derivative and subtract the ordered product in basis
% order (1,i,j,k). Studio differentiates the entire coupled residual.
m=mpweak(m,"q0",options(value="q0_t"));
m=mpweak(m,"qi",options(value="qi_t"));
m=mpweak(m,"qj",options(value="qj_t"));
m=mpweak(m,"qk",options(value="qk_t"));
string coords="q0,qi,qj,qk";
m=mpweakproduct(m,coords,"a0,ai,aj,ak",coords,H,options(scale=-1));
record s=mpweaksolve(m,options(times=linspace(0,1,11),check_tangent=true));
record spin=mpresult(s,"qk");
record cosine=mpresult(s,"qj");

% Backward Euler rotates by atan(dt) and scales by 1/sqrt(1+dt^2)
% per step. This discrete reference isolates algebra and assembly error.
real amplitude=1.5/(1.01^5);
assert(abs(spin.integral-amplitude*sin(10*atan(0.1)))<1e-8);
assert(abs(cosine.integral-amplitude*cos(10*atan(0.1)))<1e-8);
assert(s.tangent_error<1e-7 && spin.integral>0);
display("Integrated j and k coordinates",cosine.integral,spin.integral);
display("Tangent discrepancy",s.tangent_error);

figure(1);
clf();
subplot(1,2,1);
mpplot(spin);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x");
ylabel("y");
title("Final k coordinate");
subplot(1,2,2);
plot(s.times,spin.integrals);
hold("on");
plot(s.times,1.5*sin(s.times));
hold("off");
legend("Backward Euler","Exact",options(position=[0.71,0.22],columns=1,font_size=10));
plotstyle(options(context_visible=false,line_width=2));
xlabel("Time");
ylabel("Integral of k coordinate");
title("Ordered rotation");
