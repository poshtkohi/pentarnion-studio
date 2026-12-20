% A sealed square contains two species with equal diffusivity and
% a first-order reaction A -> B. The initial cosine has zero normal flux.
record grid=cadmesh(cadrectangle(0,0,1,1),0.31);
record m=mpcomponent(mpmodel("Conversion in a square"),"reactor",grid);
m=mpselect(m,"body","region");
m=mpmaterial(m,"liquid","body");
m=mpphysics(m,"chemical_reaction","A",options(diffusivity=0.1,initial="1+0.5*cos(pi*x)"));
m=mpphysics(m,"chemical_reaction","B",options(diffusivity=0.1,initial=0));
m=mpreaction(m,"A,B",[-1,1],"A","mol/(m^3*s)");

% Continue the same trajectory across two mesh changes. Resolve A with
% quadratic functions, B with linear functions. Both share physical space.
record study=mpstudy(m,"A,B",options(type="transient",method="bdf",orders=[2,1],
    end_time=1,adapt_times=[0.25,0.5],output_times=linspace(0,1,21),rtol=1e-7,atol=1e-9));
record a=mpsolve(study);
record b=mpresult(a,"B");
matrix changes=a.adapt_history;
assert(size(changes,1)==2 && changes(2,3)>changes(1,2));
assert(a.order==2 && b.order==1 && size(a.points,1)>size(b.points,1));
display("Time, cells before and after, DOFs before and after, marked",changes);

% Different node sets prevent direct row-by-row addition of a.values and
% b.values. Integrate each field on its own space before checking balance.
matrix total=a.stored+b.stored;
matrix drift=max(abs(total/total(1)-1));
matrix rate_error=max(abs(a.stored/total(1)-exp(-a.times)));
matrix exact=(1+0.5*exp(-0.1*acos(-1)^2)*cos(acos(-1)*a.points(:,1)))*exp(-1);
matrix field_error=max(abs(a.values-exact));
assert(drift(1)<1e-6 && rate_error(1)<1e-5 && field_error(1)<0.03);
display("Relative inventory drift and maximum field error",drift(1),field_error(1));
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
plot(a.times,total);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("A","B","A + B",options(position=[0.82,0.18],columns=1,font_size=9));
xlabel("Time (s)");
ylabel("Amount (mol)");
title("Inventory across mesh changes");
