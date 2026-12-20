% Two equivalent descriptions of a steady balance on a unit square.
% The exact field is 1+x. The top and bottom have zero normal flux.
record grid=cadmesh(cadrectangle(0,0,1,1),0.09);
record m=mpcomponent(mpmodel("Equivalent balance laws"),"plate",grid);
m=mpselect(m,"bulk","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"film","bulk");

% The general form specifies physical flux and the net source.
% F = -(1+x)*grad(u) + (-0.5*u + 0.25*x, 0).
% div F = (1+1.5*x) - 1.5*u - 0.75*u_x.
m=mpphysics(m,"general_form_pde","u",options(unit="1",source_unit="1/s",
    diffusion="1+x",flux_x="-0.5*u+0.25*x",source="1+1.5*x-1.5*u-0.75*u_x"));
% The coefficient form moves advection and reaction to the left side.
% div(-c*grad(v)-alpha*v+gamma) + beta.grad(v) + a*v = f.
m=mpphysics(m,"coefficient_form_pde","v",options(unit="1",source_unit="1/s",
    c="1+x",alpha_x=0.5,gamma_x="0.25*x",beta_x=0.75,a=1.5,f="1+1.5*x"));
m=mpboundary(m,"u","left","fixed",options(value=1,unit="1"));
m=mpboundary(m,"u","right","fixed",options(value=2,unit="1"));
m=mpboundary(m,"v","left","fixed",options(value=1,unit="1"));
m=mpboundary(m,"v","right","fixed",options(value=2,unit="1"));
record general=mpsolve(mpstudy(m,"u,v",options(tolerance=1e-10)));
record coefficient=mpresult(general,"v");

% The field fits linear elements exactly. F_x=-1.5-1.25*x, so the net
% source integrates to -1.25 over the unit volume.
matrix coords=general.points;
matrix nodal_error=max(abs(general.values-1-coords(:,1)));
matrix agreement=max(abs(general.values-coefficient.values));
matrix flux_gap=max(max(abs(general.flux-coefficient.flux)));
assert(nodal_error(1)<1e-7 && agreement(1)<1e-7 && flux_gap(1)<1e-7);
assert(abs(general.integral+1.25)<1e-7 && abs(coefficient.integral+1.25)<1e-7);
assert(abs(mpbalance(general))<1e-7 && abs(mpbalance(coefficient))<1e-7);
display("Nodal error, field difference and flux difference",nodal_error(1),agreement(1),flux_gap(1));

% Show the two terms in the analytical axial flux separately.
matrix pos=reshape(0:0.05:1,21,1);
matrix probe_points=[pos,0.5*ones(21,1)];
matrix values=reshape(mpprobe(general,probe_points),21,1);
matrix diffusive=-(1+pos);
matrix added=-0.5*values+0.25*pos;
figure(1);
clf();
subplot(1,2,1);
mpplot(coefficient);
axis([0,1,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Coefficient form solution");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(pos,diffusive);
hold("on");
plot(pos,added);
plot(pos,diffusive+added);
hold("off");
legend("Diffusion","Added","Total",options(position=[0.18,0.23],columns=1,font_size=10));
xlabel("Distance (m)");
ylabel("Axial flux (m/s)");
title("Flux contributions");
