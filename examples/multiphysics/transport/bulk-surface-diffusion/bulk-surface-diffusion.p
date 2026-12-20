% A closed chamber has bulk concentration c and bound density s.
% The top wall can store material and diffuse it along the wall.
record grid=cadmesh(cadrectangle(0,0,2,1),0.16);
record m=mpcomponent(mpmodel("Reversible binding"),"chamber",grid);
m=mpselect(m,"wall","boundary",options(box=[0,1,0,2,1,0]));
m=mpunknown(m,"c",options(unit="mol/m^3",initial="1+0.4*cos(pi*x/2)"));
m=mpunknown(m,"s",options(location="boundary",selection="wall",
    unit="mol/m^2",initial="0"));

% The same exchange flux appears with opposite signs. Surface
% gradients are tangential and use both Cartesian components.
m=mpweak(m,"c",options(value="c_t",dx="0.08*c_x",dy="0.08*c_y"));
m=mpweak(m,"c",options(location="boundary",selection="wall",
    value="0.2*c-0.05*s"));
m=mpweak(m,"s",options(location="boundary",selection="wall",
    value="s_t-(0.2*c-0.05*s)",dx="0.03*s_x",dy="0.03*s_y"));
record sol=mpweaksolve(m,options(method="newton",times=linspace(0,2,21)));
record surface_field=mpresult(sol,"s");

% Integrals already include the out-of-plane depth. Initial data
% are sampled on the mesh, so compare with the discrete initial amount.
matrix bulk=sol.integrals;
matrix bound=surface_field.integrals;
matrix total=bulk+bound;
assert(bound(end)>0 && bulk(end)<bulk(1));
assert(norm(total-total(1))<1e-8);
display("Initial total and final amounts in bulk and on wall (mol)",
    total(1),bulk(end),bound(end));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Dissolved tracer at 2 s (mol/m^3)");
subplot(1,2,2);
plot(sol.times,bulk);
hold("on");
plot(sol.times,bound);
plot(sol.times,total);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Dissolved","Bound","Total",options(position=[0.35,0.46],columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Amount (mol)");
title("Conservation during exchange");
