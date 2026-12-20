% The heater turns off when the spatial mean reaches 305 K.
% Local temperatures differ, so a single point cannot detect this event.
record grid=cadmesh(cadrectangle(0,0,1,1),0.14);
record m=mpcomponent(mpmodel("Thermostatic cutoff"),"sheet",grid);
m=mpselect(m,"body","region");
m=mpmaterial(m,"film","body");
m=mpparameter(m,"power",10,"W/m^3");
m=mpphysics(m,"heat_transfer","T",options(initial="300+4*(x-0.5)",
    capacity=1,conductivity=0.05,source="power-(T-300)"));
m=mpevent(m,"cutoff",options(field="T",threshold=305,direction=1,
    parameter="power",value=0));
record sheet=mpsolve(mpstudy(m,"T",options(type="transient",method="bdf",
    end_time=2,max_step=0.25,rtol=1e-9,atol=1e-8,
    output_times=linspace(0,2,41))));

% Insulated edges cancel the net conductive loss. The initial profile
% is affine with mean 300. The mean then follows 310-10*exp(-t) K,
% reaching 305 at log(2) s, between two requested snapshots.
real cutoff=log(2);
matrix mean_t=sheet.stored/sheet.measure;
real expected=300+5*exp(-(2-cutoff));
assert(sheet.events==1 && abs(sheet.event_times(1)-cutoff)<1e-5);
assert(abs(mean_t(end)-expected)<1e-4 && abs(mean_t(1)-300)<1e-7);
matrix hot=max(sheet.samples(:,15));
matrix cold=min(sheet.samples(:,15));
assert(cold(1)<305 && hot(1)>305);
display("Computed and predicted shutoff (s)",sheet.event_times(1),cutoff);
display("Temperature range at 0.7 s (K)",cold(1),hot(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(sheet,options(frame=15));
axis([0,1,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Temperature at 0.7 s (K)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(sheet.times,mean_t);
hold("on");
plot([0,2],[305,305]);
hold("off");
legend("Mean","Limit",options(position=[0.82,0.69],columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Temperature (K)");
title("Automatic cutoff");
