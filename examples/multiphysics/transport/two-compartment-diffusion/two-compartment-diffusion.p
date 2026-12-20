% Exchange across the common wall of two 1 m^3 compartments.
% The exterior is sealed. The only transfer goes from u to v.
record shape=cadfragment(cadrectangle(0,0,2,1),cadrectangle(0,0,1,1));
record grid=cadmesh(shape,0.14);
record m=mpcomponent(mpmodel("Two compartments"),"sample",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"joint","interface");
m=mpmaterial(m,"fluid_left","left");
m=mpmaterial(m,"fluid_right","right");

m=mpfield(m,"u","equation",options(selection="left",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=1,capacity=1,capacity_unit="1"));
m=mpequation(m,"u",options(diffusion="0.3"));
m=mpfield(m,"v","equation",options(selection="right",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpequation(m,"v",options(diffusion="0.3"));

real permeability=0.25;
m=mpparameter(m,"perm",permeability,"m/s");
m=mptransfer(m,"joint","u","v","perm*(u-v)","mol/(m^2*s)");
record sol=mpsolve(mpstudy(m,"u,v",options(type="transient",domains=1,method="bdf2",
    end_time=1,step=0.05,save_every=2,tolerance=1e-9,absolute_tolerance=1e-11)));
record receiver=mpresult(sol,"v");
matrix time=sol.times;
matrix donor=sol.stored;
matrix accepted=receiver.stored;
matrix transfer=receiver.exchange;
integer frames=size(time,1);
assert(frames==11 && abs(transfer(1)-permeability)<1e-8);

% Check conservation at every saved time and the sign of the wall jump at 1 s.
matrix drift=max(abs(donor+accepted-1));
matrix mismatch=max(abs(sol.exchange+transfer));
matrix jump=mpjump(sol,"u","v","joint");
matrix positive=min(jump);
assert(drift(1)<1e-8 && mismatch(1)<1e-10 && positive(1)>0);
assert(accepted(frames)>0 && accepted(frames)<0.5);
assert(transfer(frames)>0 && transfer(frames)<transfer(1));
assert(abs(mpintegrate(receiver)-accepted(frames))<1e-8);
assert(abs(mpbalance(sol))<1e-8 && abs(mpbalance(receiver))<1e-8);

% At t = 1 s an independent 1D cosine expansion predicts the amount.
% Each root of k*tan(k) = 2*perm/D lies in (j*pi, j*pi+pi/2).
% Five modes suffice here because all later exponential weights are tiny.
real pi_value=acos(-1);
real predicted=0.5;
for (mode=0:4) {
    real lower=mode*pi_value;
    real upper=lower+pi_value/2;
    for (iteration=1:42) {
        real wave_number=(lower+upper)/2;
        if (wave_number*tan(wave_number)<2*permeability/0.3) {
            lower=wave_number;
        } else {
            upper=wave_number;
        }
    }
    real wave=(lower+upper)/2;
    real factor=(sin(wave)/wave)^2/(1+sin(2*wave)/(2*wave));
    predicted=predicted-factor*exp(-0.3*wave^2);
}
assert(abs(accepted(frames)-predicted)<0.002);
display("Computed and analytical amounts at 1 s (mol)",accepted(frames),predicted);
display("Initial and final rates (mol/s)",transfer(1),transfer(frames));
display("Maximum inventory error (mol)",drift(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(receiver);
axis([1,2,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Receiver at 1 s (mol/m^3)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(time,donor);
hold("on");
plot(time,accepted);
hold("off");
legend("Donor","Receiver",options(position=[0.5,0.5],columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Amount (mol)");
title("Redistribution in a closed pair");
