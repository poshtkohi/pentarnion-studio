% Species A converts to B in an insulated unit-volume chamber.
% The reaction releases 10 J/mol. A 10 K rise doubles its rate constant.
record grid=cadmesh(cadrectangle(0,0,1,1),0.14);
record base=mpcomponent(mpmodel("Exothermic reaction"),"tank",grid);
base=mpselect(base,"liquid","region");
base=mpmaterial(base,"solution","liquid");
base=mpparameter(base,"rate0",1,"1/s");
base=mpparameter(base,"temp_coeff",0.1,"1/K");
base=mpparameter(base,"release",10,"J/mol");
native function real reaction_rate(real A,real T,real rate0,real temp_coeff) {
    return rate0*(1+temp_coeff*(T-300))*A;
}
% Equal diffusivities and thermal diffusivity make T=300+10*B a local check.
% Only the initial concentration differs between the two studies.
function record chamber(record model,string concentration) {
    record m=mpphysics(model,"chemical_reaction","A",options(diffusivity=0.05,
        initial=concentration));
    m=mpphysics(m,"chemical_reaction","B",options(diffusivity=0.05,initial=0));
    m=mpphysics(m,"heat_transfer","T",options(initial=300,capacity=1,conductivity=0.05,
        source="release*rate0*(1+temp_coeff*(T-300))*A"));
    m=mpreaction(m,"A,B",[-1,1],@reaction_rate,"mol/(m^3*s)");
    return mpsolve(mpstudy(m,"A,B,T",options(type="transient",method="bdf2",
        end_time=1,step=0.025,save_every=2,tolerance=1e-9)));
}
% The well-mixed case gives B'=1-B^2, B(0)=0.
record uniform=chamber(base,"1");
record reference=mpresult(uniform,"B");
matrix analytical=tanh(reference.times);
matrix check_error=max(abs(reference.stored-analytical));
assert(check_error(1)<0.001);

% Now put more reagent near the left wall and retain the same total.
record reactant=chamber(base,"1+0.5*cos(pi*x)");
record product=mpresult(reactant,"B");
record hot=mpresult(reactant,"T");
matrix initial_mass=reactant.stored+product.stored;
matrix drift=max(abs(initial_mass-initial_mass(1)));
matrix local_error=max(max(abs(hot.samples-300-10*product.samples)));
assert(drift(1)<1e-7 && local_error(1)<1e-6);
assert(abs(reactant.integral+product.integral)<1e-7);
assert(abs(hot.integral-10*product.integral)<1e-6);
display("Mixed chamber error and sealed inventory drift (mol)",check_error(1),drift(1));
display("Maximum temperature discrepancy (K)",local_error(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(hot);
axis([0,1,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Temperature at 1 s (K)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(reactant.times,reactant.stored);
hold("on");
plot(product.times,product.stored);
hold("off");
legend("A","B",options(location="northeast",columns=2,font_size=10));
xlabel("Time (s)");
ylabel("Amount (mol)");
title("Conversion in a sealed tank");
