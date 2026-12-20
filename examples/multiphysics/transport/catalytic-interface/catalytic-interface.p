% Substrate u binds to a catalyst on the internal wall. The bound
% intermediate b releases product v into the right compartment.
record shape=cadfragment(cadrectangle(0,0,2,1),cadrectangle(0,0,1,1));
record grid=cadmesh(shape,0.14);
record m=mpcomponent(mpmodel("Catalytic interface"),"sample",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"joint","interface");
m=mpmaterial(m,"fluid_left","left");
m=mpmaterial(m,"fluid_right","right");

m=mpfield(m,"u","equation",options(selection="left",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=1,capacity=1,capacity_unit="1"));
m=mpequation(m,"u",options(diffusion="0.4"));
m=mpfield(m,"v","equation",options(selection="right",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpequation(m,"v",options(diffusion="0.25"));
m=mpfield(m,"b","equation",options(location="interface",selection="joint",
    unit="mol/m^2",source_unit="mol/(m^2*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpequation(m,"b",options(diffusion="0.01"));

% There are 0.2 mol of sites per square metre. Binding slows as they fill.
% kcat varies along the wall, creating a gradient in the product field.
m=mpparameter(m,"sites",0.2,"mol/m^2");
m=mptransfer(m,"joint","u","b","2*u*(sites-b)-0.1*b","mol/(m^2*s)");
m=mptransfer(m,"joint","b","v","(0.5+2*y)*b","mol/(m^2*s)");
record sol=mpsolve(mpstudy(m,"u,v,b",options(type="transient",domains=1,method="bdf2",
    end_time=2,step=0.05,save_every=2,tolerance=1e-9,absolute_tolerance=1e-11)));
record product=mpresult(sol,"v");
record bound=mpresult(sol,"b");

% The catalyst forms no net material. Include the surface inventory
% when checking conservation. Occupancy cannot exceed the site density.
matrix drift=max(abs(sol.stored+product.stored+bound.stored-1));
matrix peak=max(max(bound.samples));
matrix baseline=min(min(bound.samples));
assert(peak(1)<0.2 && baseline(1)>-1e-9 && drift(1)<1e-8);
matrix top=mpprobe(product,[1.1,0.9]);
matrix bottom=mpprobe(product,[1.1,0.1]);
integer frames=size(sol.times,1);
assert(top(frames)>bottom(frames) && mpintegrate(product)>0);
assert(abs(mpbalance(bound))<1e-8);
display("Substrate, product and bound intermediate (mol)",
    mpintegrate(sol),mpintegrate(product),mpintegrate(bound));
display("Peak occupied fraction and maximum drift (mol)",peak(1)/0.2,drift(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(product);
axis([1,2,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Product at 2 s (mol/m^3)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(sol.times,bound.stored);
hold("on");
plot(sol.times,product.stored);
hold("off");
legend("Bound","Product",options(location="northwest",columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Amount (mol)");
title("Catalytic turnover");
