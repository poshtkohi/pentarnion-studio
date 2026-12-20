% One mole starts in the bulk. All four walls reversibly adsorb it.
record grid=cadmesh(cadrectangle(0,0,1,1),0.12);
record m=mpmodel("Membrane exchange");
m=mpcomponent(m,"chamber",grid,options(length_unit="m",thickness=1,thickness_unit="m"));
m=mpselect(m,"bulk","region");
m=mpselect(m,"wall","boundary");
m=mpmaterial(m,"medium","bulk");
m=mpfield(m,"u","equation",options(unit="mol/m^3",source_unit="mol/(m^3*s)",
    initial=1,capacity=1,capacity_unit="1"));
m=mpfield(m,"s","equation",options(location="boundary",selection="wall",
    unit="mol/m^2",source_unit="mol/(m^2*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpequation(m,"u",options(diffusion="0.1"));
m=mpequation(m,"s",options(diffusion="0.01"));
m=mpexchange(m,"u","s","0.4*u-0.1*s","mol/(m^2*s)");
record study=mpstudy(m,"u,s",options(type="transient",start_time=0,end_time=1,
    step=0.05,method="bdf2",save_every=2,tolerance=1e-10,absolute_tolerance=1e-12));
record sol=mpsolve(study);
record wall=mpresult(sol,"s");
matrix seconds=sol.times;
integer saved=size(seconds,1);
assert(sol.converged==1 && sol.steps==20 && saved==11);
assert(abs(seconds(1))<1e-12 && abs(seconds(saved)-1)<1e-12);
assert(abs(sol.measure-1)<1e-9 && abs(wall.measure-4)<1e-9);

% Add amounts in mol, since the two concentrations have different units.
matrix in_bulk=sol.stored;
matrix on_wall=wall.stored;
matrix total=in_bulk+on_wall;
matrix drift=max(abs(total-1));
matrix mismatch=max(abs(sol.exchange+wall.exchange));
matrix bulk_min=min(min(sol.samples));
matrix wall_min=min(min(wall.samples));
assert(abs(in_bulk(1)-1)<1e-9 && abs(on_wall(1))<1e-9);
assert(drift(1)<1e-7 && mismatch(1)<1e-9);
assert(bulk_min(1)>-1e-9 && wall_min(1)>-1e-9);

% At equilibrium s=4*u and u+4*s=1 in SI units. The walls approach 16/17 mol.
matrix uptake=wall.exchange;
matrix bulk_defect=max(abs(sol.balance_history));
matrix wall_defect=max(abs(wall.balance_history));
assert(abs(uptake(1)-1.6)<1e-8 && bulk_defect(1)<1e-7 && wall_defect(1)<1e-7);
matrix gains=on_wall(2:saved)-on_wall(1:saved-1);
matrix smallest_gain=min(gains);
assert(smallest_gain(1)>0 && on_wall(saved)<16/17);
assert(uptake(saved)>0 && uptake(saved)<uptake(2));
display("Bulk and wall amounts after 1 s (mol)",in_bulk(saved),on_wall(saved));
display("Wall amount at equilibrium (mol)",16/17);
display("Maximum inventory error (mol)",drift(1));
display("Maximum exchange mismatch (mol/s)",mismatch(1));
figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(field="u"));
axis([0,1,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Bulk concentration at 1 s (mol/m^3)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(seconds,in_bulk);
hold("on");
plot(seconds,on_wall);
plot(seconds,total);
hold("off");
ylim([0,1.03]);
legend("Dissolved","Adsorbed","Total",options(location="southeast",columns=1,font_size=9));
xlabel("Time (s)");
ylabel("Amount (mol)");
title("Conservation during adsorption");
