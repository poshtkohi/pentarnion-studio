% A -> B is 1000 times faster than B -> C. All three species diffuse
% in the same sealed reactor, so their total amount must remain fixed.
record grid=cadmesh(cadrectangle(0,0,1,1),0.19);
record m=mpcomponent(mpmodel("Two reaction scales"),"reactor",grid);
m=mpselect(m,"liquid","region");
m=mpmaterial(m,"solvent","liquid");
m=mpparameter(m,"fast",500,"1/s");
m=mpparameter(m,"slow",0.5,"1/s");
m=mpphysics(m,"chemical_reaction","A",options(diffusivity=0.05,
    initial="1+0.5*cos(pi*x)"));
m=mpphysics(m,"chemical_reaction","B",options(diffusivity=0.05));
m=mpphysics(m,"chemical_reaction","C",options(diffusivity=0.05));
m=mpreaction(m,"A,B",[-1,1],"fast*A","mol/(m^3*s)");
m=mpreaction(m,"B,C",[-1,1],"slow*B","mol/(m^3*s)");

% Logarithmic spacing resolves the short conversion and long decay.
matrix report=[0,exp(linspace(log(1e-4),log(1.7),50)),2];
record a=mpsolve(mpstudy(m,"A,B,C",options(type="transient",method="bdf",
    end_time=2,initial_step=1e-7,max_step=0.2,rtol=1e-7,atol=1e-10,
    output_times=report)));
record b=mpresult(a,"B");
record c=mpresult(a,"C");

% Integrate the PDEs over the reactor. Diffusion then cancels.
% Use the measured initial amount to remove mesh quadrature error.
real inventory=a.stored(1);
matrix total=a.stored+b.stored+c.stored;
matrix exact_a=inventory*exp(-500*a.times);
matrix exact_b=inventory*(500/499.5)*(exp(-0.5*a.times)-exp(-500*a.times));
matrix error_a=max(abs(a.stored-exact_a));
matrix error_b=max(abs(b.stored-exact_b));
matrix drift=max(abs(total-inventory));
assert(drift(1)<1e-6 && error_a(1)<1e-5 && error_b(1)<1e-5);
display("A and B amount errors (mol)",error_a(1),error_b(1));
display("Inventory drift (mol)",drift(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(b);
axis([0,1,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Intermediate B at 2 s (mol/m^3)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
matrix log_time=log10(a.times(2:end));
plot(log_time,a.stored(2:end));
hold("on");
plot(log_time,b.stored(2:end));
plot(log_time,c.stored(2:end));
hold("off");
legend("A","B","C",options(position=[0.58,0.42],columns=1,font_size=10));
xlabel("log10(time / 1 s)");
ylabel("Amount (mol)");
title("Fast conversion and slow decay");
