% Two unit squares are separated by a one-metre gap. Each field responds
% to the spatial mean of the other. A zero-mean source drives the gradient.
record left=cadmesh(cadrectangle(0,0,1,1),0.16);
record right=cadmesh(cadrectangle(2,0,1,1),0.22);
record m=mpcomponent(mpmodel("Mean feedback"),"sample",left);
m=mpunknown(m,"u",options(unit="1",initial="1"));
m=mpweak(m,"u",options(value="u_t-(x-0.5)",dx="0.08*u_x",dy="0.08*u_y"));
m=mpcomponent(m,"controller",right);
m=mpunknown(m,"v",options(unit="1",initial="0"));
m=mpweak(m,"v",options(value="v_t",dx="0.08*v_x",dy="0.08*v_y"));

% A mean link drives only its target. Define the return path explicitly.
m=mplink(m,"u","v",options(mode="mean",rate=1));
m=mplink(m,"v","u",options(mode="mean",rate=3));
record s=mpweaksolve(m,options(times=linspace(0,1.5,31),method="newton"));
record feedback=mpresult(s,"v");

% The means U and V satisfy U'=3(V-U) and V'=U-V. Thus U+3V=1.
matrix invariant=s.integrals+3*feedback.integrals;
assert(norm(invariant-1)<1e-7);
assert(abs(feedback.integral-0.25)<0.002);
matrix spread=max(s.values)-min(s.values);
assert(spread(1)>0.1);
display("Final sample and controller means",s.integral,feedback.integral);
display("Weighted mean invariant",invariant(end));

figure(1);
clf();
subplot(1,2,1);
mpplot(s);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Sample at 1.5 s");
subplot(1,2,2);
plot(s.times,s.integrals);
hold("on");
plot(s.times,feedback.integrals);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Sample","Controller",options(position=[0.68,0.75],font_size=10));
xlabel("Time (s)");
ylabel("Spatial mean");
title("Response to mean feedback");
