% Two conducting compartments meet at a thin membrane. Each has
% length 1 m, area 1 m^2 and conductivity 2 S/m in this scaled test.
record shape=cadfragment(cadrectangle(0,0,2,1),cadrectangle(0,0,1,1));
record grid=cadmesh(shape,0.18);
record m=mpcomponent(mpmodel("Voltage-gated current"),"sample",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"membrane","interface");
m=mpselect(m,"positive","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"ground","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"first","left");
m=mpmaterial(m,"second","right");

% At g=0 the membrane has resistance 5 ohms, so I=1/6 A.
% Initialise both potentials from this quasi-static solution.
m=mpphysics(m,"electric_currents","Va",options(selection="left",
    conductivity=2,initial="1-x/12"));
m=mpphysics(m,"electric_currents","Vb",options(selection="right",
    conductivity=2,initial="(2-x)/12"));
m=mpboundary(m,"Va","positive","fixed",options(value=1,unit="V"));
m=mpboundary(m,"Vb","ground","fixed",options(value=0,unit="V"));

% A local state controls conductance. The instantaneous voltage jump
% controls the opening rate. The voltage scale is 1 V.
m=mpparameter(m,"vscale",1,"V");
m=mpparameter(m,"rate",4,"1/s");
m=mpphysics(m,"membrane_transport","g",options(selection="membrane",
    unit="1",source_unit="1/s",initial=0));
m=mpkinetics(m,"g","rate*((Va-Vb)/vscale*(1-g)-g)");
m=mptransfer(m,"membrane","Va","Vb","(0.2+0.8*g)*(Va-Vb)","A/m^2");
record left=mpsolve(mpstudy(m,"Va,Vb,g",options(type="transient",method="bdf2",
    end_time=2,step=0.025,save_every=2,tolerance=1e-9)));
record right=mpresult(left,"Vb");
record gate=mpresult(left,"g");

% For an opening fraction g, the contact conductance is G=0.2+0.8*g.
% A series resistance of 1 ohm gives current I=G/(1+G) at 1 V.
matrix opening=mpprobe(gate,[1,0.5]);
matrix jump=mpprobe(left,[1,0.5])-mpprobe(right,[1,0.5]);
matrix conductance=0.2+0.8*opening;
matrix law_error=max(abs(right.exchange.*(1+conductance)-conductance));
matrix loop_error=max(abs(jump+right.exchange-1));
matrix imbalance=max(abs(left.exchange+right.exchange));
assert(law_error(1)<1e-7 && loop_error(1)<1e-7 && imbalance(1)<1e-9);
% At equilibrium 0.8*g^2+2.2*g-1=0. Select the positive root.
real limiting=(sqrt(2.2^2+3.2)-2.2)/1.6;
assert(abs(mpaverage(gate)-limiting)<1e-5);
assert(abs(right.exchange(1)-1/6)<1e-8 && right.exchange(end)>right.exchange(1));
display("Final gate and equilibrium prediction",mpaverage(gate),limiting);
display("Initial and final membrane currents (A)",right.exchange(1),right.exchange(end));

figure(1);
clf();
subplot(1,2,1);
mpplot(left);
axis([0,1,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Left potential at 2 s (V)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(left.times,right.exchange);
hold("on");
plot(left.times,jump);
hold("off");
legend("I / 1 A","Drop / 1 V",options(position=[0.5,0.5],columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Normalised value");
title("Feedback across membrane");
