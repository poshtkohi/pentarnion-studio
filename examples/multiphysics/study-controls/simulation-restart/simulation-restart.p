% A concentration pulse diffuses as it decays. The removal rate changes
% before the checkpoint and again after it. Both changes matter.
record grid=cadmesh(cadrectangle(0,0,1,1),0.18);
record m=mpcomponent(mpmodel("Interrupted reaction"),"sheet",grid);
m=mpselect(m,"bulk","region");
m=mpmaterial(m,"fluid","bulk");
m=mpparameter(m,"rate",0.2,"1/s");
m=mpphysics(m,"transport_diluted_species","A",options(diffusivity=0.02,
    initial="1+0.7*cos(pi*x)",source="-rate*A"));
m=mpevent(m,"accelerate",options(time=0.4,parameter="rate",value=2));
m=mpevent(m,"slow",options(time=1.4,parameter="rate",value=0.1));
record part=mpsolve(mpstudy(m,"A",options(type="transient",method="bdf",
    end_time=1,max_step=0.1,rtol=1e-8,atol=1e-10,output_times=linspace(0,1,11))));

% Never overwrite another checkpoint. Remove only our own temporary
% file once its contents are safely in memory.
path checkpoint=fs.path("interrupted-reaction.mpstate");
assert(!fs.exists(checkpoint));
mpsave(part,"interrupted-reaction.mpstate");
assert(fs.is_file(checkpoint));
record loaded=mpload("interrupted-reaction.mpstate");
fs.remove(checkpoint);
record restarted=mpresume(loaded,options(end_time=2,output_times=linspace(1,2,11)));

% Compare every node at all 11 shared reporting times from 1 s to 2 s.
% The sealed integral has an exact decay factor exp(-0.2*0.4-2-0.1*0.6).
record whole=mpsolve(mpstudy(m,"A",options(type="transient",method="bdf",
    end_time=2,max_step=0.1,rtol=1e-8,atol=1e-10,output_times=linspace(0,2,21))));
matrix difference=max(max(abs(restarted.samples-whole.samples(:,11:21))));
assert(loaded.events==1 && restarted.events==1 && whole.events==2);
assert(abs(restarted.event_times(1)-1.4)<1e-9);
real exact=whole.stored(1)*exp(-2.14);
assert(difference(1)<2e-6 && abs(restarted.stored(end)-exact)<2e-6);
assert(abs(restarted.time-2)<1e-12 && abs(part.time-1)<1e-12);
display("Largest restart discrepancy (mol/m^3)",difference(1));
display("Expected and resumed amounts (mol)",exact,restarted.stored(end));

figure(1);
clf();
subplot(1,2,1);
mpplot(restarted);
axis([0,1,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Concentration at 2 s (mol/m^3)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(part.times,part.stored);
hold("on");
plot(restarted.times,restarted.stored);
hold("off");
legend("Before","Resumed",options(location="northeast",columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Amount (mol)");
title("A checkpoint at 1 s");
