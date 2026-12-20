% A sealed square contains two species with equal diffusivity and
% a first-order reaction A -> B. The initial cosine has zero normal flux.
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record m=mpcomponent(mpmodel("Conversion in a square"),"reactor",grid);
m=mpselect(m,"body","region");
m=mpmaterial(m,"liquid","body");
m=mpphysics(m,"chemical_reaction","A",options(diffusivity=0.1,initial="1+0.5*cos(pi*x)"));
m=mpphysics(m,"chemical_reaction","B",options(diffusivity=0.1,initial=0));
m=mpreaction(m,"A,B",[-1,1],"A","mol/(m^3*s)");

% Each refinement repeats the transient from t=0 at the same output times.
record study=mpstudy(m,"A,B",options(type="transient",method="bdf",end_time=1,
    output_times=linspace(0,1,21),rtol=1e-8,atol=1e-10));
record a=mpsolve(study,options(spatial_adaptive=true,max_refinements=2,
    spatial_rtol=1e-5,max_elements=8000,indicator="recovery",
    field="A",quantity="maximum"));
matrix history=a.spatial_history;
assert(a.spatial_levels>=2 && history(end,2)>history(1,2));
display("Cells, unknowns and maximum",history(:,2:4));
display("Spatial stopping reason",a.spatial_status);
record b=mpresult(a,"B");

% Compare the total amount at every time and the final spatial profile.
matrix total=a.stored+b.stored;
matrix drift=max(abs(total-total(1)));
matrix decay_error=max(abs(a.stored-total(1)*exp(-a.times)));
real pi_val=acos(-1);
matrix exact=(1+0.5*exp(-0.1*pi_val^2)*cos(pi_val*a.points(:,1)))*exp(-1);
matrix field_error=max(abs(a.values-exact));
assert(drift(1)<1e-7 && decay_error(1)<1e-6 && field_error(1)<0.05);
display("Final field error (mol/m^3) and total drift (mol)",field_error(1),drift(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(a);
axis([0,1,0,1]);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Reactant at 1 s (mol/m^3)");
subplot(1,2,2);
plot(a.times,a.stored);
hold("on");
plot(b.times,b.stored);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("A","B",options(location="northeast",columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Amount (mol)");
title("Conversion in a sealed chamber");
