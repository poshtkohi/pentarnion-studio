% Two conductive slabs share a capacitive membrane at x=1.
% Each slab has conductivity 2 S/m and resistance 0.5 ohm.
record shape=cadfragment(cadrectangle(0,0,2,1),cadrectangle(0,0,1,1));
record grid=cadmesh(shape,0.24);
record m=mpcomponent(mpmodel("Membrane charging"),"device",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"film","interface");
m=mpselect(m,"source","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"ground","boundary",options(box=[2,0,0,2,1,0]));

% An uncharged membrane starts with zero jump. The initial potential
% drops linearly from 1 V to 0 V through the two conducting regions.
m=mpunknown(m,"Va",options(selection="left",unit="V",initial="1-0.5*x"));
m=mpunknown(m,"Vb",options(selection="right",unit="V",initial="1-0.5*x"));
m=mpunknown(m,"Vm",options(location="interface",selection="film",unit="V",initial="0"));
m=mpessential(m,"Va","source",1);
m=mpessential(m,"Vb","ground",0);
m=mpweak(m,"Va",options(selection="left",dx="2*Va_x",dy="2*Va_y"));
m=mpweak(m,"Vb",options(selection="right",dx="2*Vb_x",dy="2*Vb_y"));

% The membrane carries capacitance 1 F/m^2 and conductance 1 S/m^2.
% Current enters one slab and leaves the other. The interface row
% enforces Vm = Va - Vb. Only Vm has a time derivative.
m=mpweak(m,"Va",options(location="interface",selection="film",value="Vm_t+Vm"));
m=mpweak(m,"Vb",options(location="interface",selection="film",value="-Vm_t-Vm"));
m=mpweak(m,"Vm",options(location="interface",selection="film",value="Vm-Va+Vb"));
record sol=mpweaksolve(m,options(method="newton",times=linspace(0,2,41)));
record film=mpresult(sol,"Vm");

% Unit membrane area makes the integral numerically equal to its mean.
% Compare both the backward Euler recurrence and the continuous RC law.
matrix voltage=film.integrals;
matrix exact=0.5*(1-exp(-2*sol.times));
matrix discrete=0.5*(1-exp(-log(1.1)*sol.times/0.05));
assert(norm(voltage-discrete)<1e-8);
assert(norm(voltage-exact)<0.06 && voltage(end)<0.5);
display("Final voltage and continuous reference (V)",voltage(end),exact(end));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Supply-side potential at 2 s (V)");
subplot(1,2,2);
plot(sol.times,voltage);
hold("on");
plot(sol.times,exact);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Backward Euler","Exact",options(position=[0.71,0.22],columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Membrane voltage (V)");
title("Charging under a 1 V bias");
