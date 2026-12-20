% Two layers, each 1 mm long. The out-of-plane thickness is 1 mm.
record slab=cadfragment(cadrectangle(0,0,2,1),cadrectangle(0,0,1,1));
record grid=cadmesh(slab,0.14);
record m=mpmodel("Slab");
m=mpcomponent(m,"part",grid,options(length_unit="mm",thickness=1,thickness_unit="mm"));

% Each box lists the lower and upper corners in millimetres.
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"hot","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"cold","boundary",options(box=[2,0,0,2,1,0]));
m=mpselect(m,"middle","interface",options(box=[1,0,0,1,1,0]));
matrix interface_edges=mpindices(m,"middle");
assert(size(interface_edges,1)==grid.interface_count && grid.interface_count>0);

m=mpmaterial(m,"first","left",options(conductivity=2,conductivity_unit="W/(m*K)"));
m=mpmaterial(m,"second","right",options(conductivity=4,conductivity_unit="W/(m*K)"));
m=mpfield(m,"T","heat");
m=mpboundary(m,"T","hot","fixed",options(value=350,unit="K"));
m=mpboundary(m,"T","cold","fixed",options(value=290,unit="K"));
m=mpinterface(m,"T","middle","continuity");
record study=mpstudy(m,"T",options(tolerance=1e-11));
record sol=mpsolve(study);
assert(sol.converged==1 && abs(sol.measure-2e-9)<1e-16);

% At perfect contact, both linear profiles reach 310 K at x = 1 mm.
matrix points=sol.points;
matrix temperature=sol.values;
matrix supply=sol.reactions;
real heat_rate=0;
for (node=1:size(points,1)) {
    real x_mm=1000*points(node,1);
    real expected=350-40*x_mm;
    if (x_mm>1) { expected=310-20*(x_mm-1); }
    assert(abs(temperature(node,1)-expected)<1e-5);
    if (abs(x_mm)<1e-9) { heat_rate=heat_rate+supply(node,1); }
}
matrix flux=sol.flux;
matrix axial_error=max(abs(flux(:,1)-80000));
matrix transverse=max(abs(flux(:,2)));
assert(axial_error(1)<0.1 && transverse(1)<0.1);
assert(abs(heat_rate-0.08)<1e-7 && abs(sol.balance)<1e-7);
display("Heat supplied at the hot edge (W)",heat_rate);
display("Maximum axial flux error (W/m^2)",axial_error(1));
display("Net heat supply (W) and residual",sol.balance,sol.residual);
figure(1);
clf();
mpplot(sol);
axis([0,0.002,0,0.001]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Slab temperature (K)");
