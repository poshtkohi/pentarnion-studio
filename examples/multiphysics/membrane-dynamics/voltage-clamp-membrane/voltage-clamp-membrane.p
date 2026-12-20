% A rectangular voltage clamp is applied to two conducting blocks.
% The membrane sees only the part of the voltage that remains after
% the drop across the two blocks. They have 1 ohm resistance in series.
record shape=cadfragment(cadrectangle(0,0,2,1),cadrectangle(0,0,1,1));
record grid=cadmesh(shape,0.3);
record m=mpcomponent(mpmodel("Voltage clamp"),"sample",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"membrane","interface");
m=mpselect(m,"terminal","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"ground","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"first","left");
m=mpmaterial(m,"second","right");
m=mpparameter(m,"drive",0,"V");
m=mpphysics(m,"electric_currents","Va",options(selection="left",conductivity=2));
m=mpphysics(m,"electric_currents","Vb",options(selection="right",conductivity=2));
m=mpboundary(m,"Va","terminal","fixed",options(value="drive",unit="V"));
m=mpboundary(m,"Vb","ground","fixed",options(value=0,unit="V"));

% The gate responds to the voltage across the membrane. It also
% controls the local conductance in the current transfer law.
m=mpphysics(m,"membrane_transport","g",options(selection="membrane",
    unit="1",source_unit="1/s",initial=0));
m=mpkinetics(m,"g","4*((Va-Vb)*(1-g)-g)");
m=mptransfer(m,"membrane","Va","Vb","(0.2+0.8*g)*(Va-Vb)","A/m^2");
m=mpevent(m,"apply",options(time=0.2,parameter="drive",value=1));
m=mpevent(m,"release",options(time=1.2,parameter="drive",value=0));
record left=mpsolve(mpstudy(m,"Va,Vb,g",options(type="transient",method="bdf",
    end_time=2,max_step=0.1,output_times=linspace(0,2,41),
    rtol=1e-7,atol=[1e-8,1e-8,1e-9])));
record right=mpresult(left,"Vb");
record gate=mpresult(left,"g");

% The gate cannot jump. Current starts at 1/6 A when the pulse begins,
% then drops immediately to zero on release. The gate decays at 4/s.
matrix opening=mpprobe(gate,[1,0.5]);
matrix current=right.exchange;
matrix release_decay=opening(25)*exp(-4*(left.times(25:end)-1.2));
matrix decay_error=max(abs(opening(25:end)-release_decay));
matrix imbalance=max(abs(current+left.exchange));
assert(left.events==2 && abs(current(5)-1/6)<1e-6);
assert(current(24)>0.3 && abs(current(25))<1e-6);
assert(opening(25)>0.35 && decay_error(1)<1e-5 && imbalance(1)<1e-8);
display("Opening at release and final time",opening(25),opening(end));
display("Maximum post-clamp decay error",decay_error(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(left,options(frame=15));
axis([0,1,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Potential during clamp (V)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(left.times,opening);
hold("on");
plot(left.times,current);
hold("off");
legend("Gate","I / 1 A",options(position=[0.84,0.76],columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Normalised value");
title("Gate and membrane current");
