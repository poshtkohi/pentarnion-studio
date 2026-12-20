% Two solutes start at 1 mol/m^3 in the left compartment.
% Both diffuse at the same rate. A local gate favours solute A.
record shape=cadfragment(cadrectangle(0,0,2,1),cadrectangle(0,0,1,1));
record grid=cadmesh(shape,0.18);
record m=mpcomponent(mpmodel("Selective membrane"),"sample",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"joint","interface");
m=mpmaterial(m,"fluid_left","left");
m=mpmaterial(m,"fluid_right","right");

m=mpfield(m,"Al","equation",options(selection="left",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=1,capacity=1,capacity_unit="1"));
m=mpequation(m,"Al",options(diffusion="0.25"));
m=mpfield(m,"Ar","equation",options(selection="right",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpequation(m,"Ar",options(diffusion="0.25"));
m=mpfield(m,"Bl","equation",options(selection="left",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=1,capacity=1,capacity_unit="1"));
m=mpequation(m,"Bl",options(diffusion="0.25"));
m=mpfield(m,"Br","equation",options(selection="right",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpequation(m,"Br",options(diffusion="0.25"));

% At each point on the membrane, g follows an ODE and a follows
% an algebraic constraint. The initial values satisfy a=g^2.
m=mpfield(m,"g","equation",options(location="interface",selection="joint",
    unit="1",source_unit="1/s",initial=0,capacity=1,capacity_unit="1"));
m=mpfield(m,"a","equation",options(location="interface",selection="joint",
    unit="1",source_unit="1",initial=0));
m=mpkinetics(m,"g","2*(1-g)");
m=mpkinetics(m,"a","a-g*g",options(algebraic=1));
m=mptransfer(m,"joint","Al","Ar","0.6*a*(Al-Ar)","mol/(m^2*s)");
m=mptransfer(m,"joint","Bl","Br","0.06*a*(Bl-Br)","mol/(m^2*s)");
record sol=mpsolve(mpstudy(m,"Al,Ar,Bl,Br,g,a",options(type="transient",domains=1,method="bdf2",
    end_time=1,step=0.025,save_every=4,tolerance=1e-9,absolute_tolerance=1e-11)));
record fast=mpresult(sol,"Ar");
record slow=mpresult(sol,"Br");
record other=mpresult(sol,"Bl");
record gate=mpresult(sol,"g");
record opening=mpresult(sol,"a");

% Check the ODE against g(t)=1-exp(-2t), and the constraint at every node.
matrix gates=gate.samples;
matrix fractions=opening.samples;
matrix dae_error=max(max(abs(fractions-gates.*gates)));
assert(dae_error(1)<1e-8 && abs(mpaverage(gate)-(1-exp(-2)))<0.002);
matrix drift_a=max(abs(sol.stored+fast.stored-1));
matrix drift_b=max(abs(other.stored+slow.stored-1));
assert(drift_a(1)<1e-8 && drift_b(1)<1e-8);
real amount_a=mpintegrate(fast);
real amount_b=mpintegrate(slow);
assert(amount_a>amount_b && amount_b>0 && amount_a<0.5);
% A larger permeability reduces the concentration jump across the joint.
matrix jump_a=mpjump(sol,"Al","Ar","joint");
matrix jump_b=mpjump(sol,"Bl","Br","joint");
matrix jump_gap=min(jump_b-jump_a);
matrix remaining=min(jump_a);
assert(jump_gap(1)>0 && remaining(1)>0);
display("Amounts received of A and B (mol)",amount_a,amount_b);
display("Open fraction and maximum constraint error",mpaverage(opening),dae_error(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(fast);
axis([1,2,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Solute A at 1 s (mol/m^3)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(sol.times,fast.stored);
hold("on");
plot(sol.times,slow.stored);
hold("off");
legend("Solute A","Solute B",options(location="northwest",columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Amount received (mol)");
title("Effect of membrane selectivity");
