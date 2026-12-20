% A 2 mm conductor with a 1 mm by 1 mm cross-section.
record block=cadbox(0,0,0,2,1,1);
record grid=cadmesh(block,0.26);
record m=mpmodel("Conductor");
m=mpcomponent(m,"part",grid,options(length_unit="mm"));
m=mpselect(m,"bulk","region");
m=mpselect(m,"terminal","boundary",options(box=[0,0,0,0,1,1]));
m=mpselect(m,"ground","boundary",options(box=[2,0,0,2,1,1]));
m=mpmaterial(m,"conductor","bulk",options(conductivity=10,conductivity_unit="S/m"));
m=mpfield(m,"V","electric");
m=mpboundary(m,"V","terminal","fixed",options(value=1,unit="V"));
m=mpboundary(m,"V","ground","fixed",options(value=0,unit="V"));
record study=mpstudy(m,"V",options(tolerance=1e-11));
record sol=mpsolve(study);
assert(sol.converged==1 && abs(sol.measure-2e-9)<1e-16);

% The voltage decreases linearly. The current flows in the positive x direction.
matrix points=sol.points;
matrix voltage=sol.values;
matrix supply=sol.reactions;
real current=0;
for (node=1:size(points,1)) {
    real x_m=points(node,1);
    assert(abs(voltage(node,1)-(1-500*x_m))<1e-8);
    if (abs(x_m)<1e-12) { current=current+supply(node,1); }
}
matrix density=sol.flux;
matrix axial_error=max(abs(density(:,1)-5000));
matrix transverse=max(max(abs(density(:,2:3))));
assert(axial_error(1)<1e-3 && transverse(1)<1e-3);
assert(abs(current-0.005)<1e-9 && abs(sol.balance)<1e-9);
display("Terminal current (mA)",1000*current);
display("Resistance (ohms)",1/current);
display("Net current (A) and residual",sol.balance,sol.residual);
figure(1);
clf();
mpplot(sol);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-158,elevation=20));
title("Electric potential (V)");
