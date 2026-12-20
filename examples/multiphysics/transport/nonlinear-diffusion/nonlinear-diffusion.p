% The exact profile u=1+x has flux (-(1+x)^2,0) and source -2*u.
% All coordinates are in metres. The out-of-plane thickness is 1 m.
record grid=cadmesh(cadrectangle(0,0,1,1),0.05);
record m=mpmodel("Nonlinear diffusion");
m=mpcomponent(m,"film",grid,options(length_unit="m",thickness=1,thickness_unit="m"));
m=mpselect(m,"bulk","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"medium","bulk");
m=mpfield(m,"u","equation",options(unit="1",source_unit="1/s",initial=1.5));
m=mpequation(m,"u",options(diffusion="u^2",source="-2*u"));
m=mpboundary(m,"u","left","fixed",options(value=1,unit="1"));
m=mpboundary(m,"u","right","fixed",options(value=2,unit="1"));
record study=mpstudy(m,"u",options(coupling="fully_coupled",jacobian="automatic",
    tolerance=1e-10,absolute_tolerance=1e-12,max_iterations=40));
record sol=mpsolve(study);
assert(sol.converged==1 && abs(sol.measure-1)<1e-10);

% The finite element profile is linear even though the flux is quadratic.
matrix points=sol.points;
matrix nodal_error=max(abs(sol.values-(1+points(:,1))));
assert(nodal_error(1)<1e-7);
matrix cells=sol.cells;
matrix src=sol.sources;
matrix flux=sol.flux;
% For a linear triangle, integrate u and u^2 exactly from its three vertices.
matrix a=1+points(cells(:,1),1);
matrix b=1+points(cells(:,2),1);
matrix c=1+points(cells(:,3),1);
matrix mean_u=(a+b+c)/3;
matrix mean_square=(a.*a+b.*b+c.*c+a.*b+b.*c+c.*a)/6;
matrix ds=max(abs(src+2*mean_u));
matrix df=max(abs(flux(:,1)+mean_square)+abs(flux(:,2)));
real source_error=ds(1);
real flux_error=df(1);
assert(source_error<1e-7 && flux_error<1e-6);

% Boundary supplies are positive inward. Four units enter and one leaves.
matrix supply=sol.reactions;
% Reactions are zero off the ends, so x separates the two supplies.
matrix left_total=sum((1-points(:,1)).*supply);
matrix right_total=sum(points(:,1).*supply);
real from_left=left_total(1);
real from_right=right_total(1);
assert(abs(from_left+1)<1e-7 && abs(from_right-4)<1e-7);
assert(abs(sol.integral+3)<1e-7 && abs(sol.balance)<1e-7);
display("Newton steps and backtracks",sol.iterations,sol.backtracks);
display("Maximum nodal error",nodal_error(1));
display("Maximum cell flux error (m/s)",flux_error);
display("Left supply, right supply and integrated source (m^3/s)",from_left,from_right,sol.integral);
figure(1);
clf();
mpplot(sol);
axis([0,1,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Nonlinear diffusion, u (dimensionless)");
