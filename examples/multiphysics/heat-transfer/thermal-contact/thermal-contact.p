% Two 1 mm cubes share a contact face at x = 1 mm.
record block=cadfragment(cadbox(0,0,0,2,1,1),cadbox(0,0,0,1,1,1));
record grid=cadmesh(block,0.26);
assert(grid.interface_count>0);
record m=mpmodel("Thermal contact");
m=mpcomponent(m,"part",grid,options(length_unit="mm"));
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,1]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,1]));
m=mpselect(m,"hot","boundary",options(box=[0,0,0,0,1,1]));
m=mpselect(m,"cold","boundary",options(box=[2,0,0,2,1,1]));
m=mpselect(m,"middle","interface",options(box=[1,0,0,1,1,1]));
m=mpmaterial(m,"first","left",options(conductivity=2,conductivity_unit="W/(m*K)"));
m=mpmaterial(m,"second","right",options(conductivity=4,conductivity_unit="W/(m*K)"));
m=mpfield(m,"T","heat");
m=mpboundary(m,"T","hot","fixed",options(value=350,unit="K"));
m=mpboundary(m,"T","cold","fixed",options(value=290,unit="K"));
m=mpinterface(m,"T","middle","contact",options(coefficient=4000,coefficient_unit="W/(m^2*K)"));
record study=mpstudy(m,"T",options(tolerance=1e-11));
record sol=mpsolve(study);
assert(sol.converged==1 && abs(sol.measure-2e-9)<1e-16);

% A point on the contact has two temperatures. Gather the nodes from
% each material's own connectivity so that the two traces remain separate.
matrix points=sol.points;
matrix cells=sol.cells;
matrix temperature=sol.values;
assert(size(points,1)>grid.node_count);
matrix first_rows=cells(mpindices(m,"left"),:);
matrix second_rows=cells(mpindices(m,"right"),:);
matrix first_nodes=reshape(first_rows,numel(first_rows),1);
matrix second_nodes=reshape(second_rows,numel(second_rows),1);
matrix x_left=points(first_nodes,1);
matrix x_right=points(second_nodes,1);
matrix t_left=temperature(first_nodes,1);
matrix t_right=temperature(second_nodes,1);
matrix left_error=max(abs(t_left-(350-30000*x_left)));
matrix right_error=max(abs(t_right-(305-15000*(x_right-0.001))));
assert(left_error(1)<1e-5 && right_error(1)<1e-5);

% Each linear profile decreases with x. Their inner endpoints give the jump.
matrix left_min=min(t_left);
matrix right_max=max(t_right);
real hot_trace=left_min(1);
real cold_trace=right_max(1);
assert(abs(hot_trace-320)<1e-5 && abs(cold_trace-305)<1e-5);
matrix flux=sol.flux;
matrix axial_error=max(abs(flux(:,1)-60000));
matrix transverse=max(max(abs(flux(:,2:3))));
assert(axial_error(1)<0.1 && transverse(1)<0.1);
matrix supply=sol.reactions;
real heat_rate=0;
for (node_id=1:size(points,1)) {
    if (abs(points(node_id,1))<1e-12) { heat_rate=heat_rate+supply(node_id,1); }
}
assert(abs(heat_rate-0.06)<1e-7 && abs(sol.balance)<1e-7);
display("Contact temperatures (K)",hot_trace,cold_trace);
display("Temperature jump (K) and heat rate (W)",hot_trace-cold_trace,heat_rate);
display("Net heat supply (W) and residual",sol.balance,sol.residual);
figure(1);
clf();
mpplot(sol);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-158,elevation=20));
title("Temperature across the contact (K)");
