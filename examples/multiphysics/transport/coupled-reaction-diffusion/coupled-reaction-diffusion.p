% Two dimensionless concentrations exchange at a rate of 1/s.
% Both diffuse at 1 m^2/s. The top and bottom carry zero normal flux.
record grid=cadmesh(cadrectangle(0,0,1,1),0.04);
record m=mpmodel("Reaction and diffusion");
m=mpcomponent(m,"film",grid,options(length_unit="m",thickness=1,thickness_unit="m"));
m=mpselect(m,"bulk","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"medium","bulk");
m=mpfield(m,"u","equation",options(unit="1",source_unit="1/s",initial=1));
m=mpfield(m,"v","equation",options(unit="1",source_unit="1/s",initial=0));
m=mpequation(m,"u",options(diffusion="1",source="v-u"));
m=mpequation(m,"v",options(diffusion="1",source="u-v"));
m=mpboundary(m,"u","left","fixed",options(value=1,unit="1"));
m=mpboundary(m,"u","right","fixed",options(value=1,unit="1"));
m=mpboundary(m,"v","left","fixed",options(value=0,unit="1"));
m=mpboundary(m,"v","right","fixed",options(value=0,unit="1"));

% Use identical field order, mesh, initial values and stopping tolerances.
record together=mpstudy(m,"u,v",options(coupling="fully_coupled",jacobian="automatic",
    tolerance=1e-10,absolute_tolerance=1e-12,max_iterations=40));
record separate=mpstudy(m,"u,v",options(coupling="segregated",jacobian="automatic",
    tolerance=1e-10,absolute_tolerance=1e-12,max_iterations=40));
record sol=mpsolve(together);
record split_sol=mpsolve(separate);
assert(sol.converged==1 && split_sol.converged==1);
record first=mpresult(sol,"u");
record second=mpresult(sol,"v");
record split_u=mpresult(split_sol,"u");
record split_v=mpresult(split_sol,"v");

% Adding gives u+v=1. Subtracting gives w''=2*w for w=u-v.
matrix points=first.points;
matrix u_values=first.values;
matrix v_values=second.values;
real root_two=sqrt(2);
matrix w=cosh(root_two*(points(:,1)-0.5))/cosh(root_two/2);
matrix du=max(abs(u_values-(1+w)/2));
matrix dv=max(abs(v_values-(1-w)/2));
real profile_error=du(1);
if (dv(1)>profile_error) { profile_error=dv(1); }
matrix total_error=max(abs(u_values+v_values-1));
matrix difference_u=max(abs(u_values-split_u.values));
matrix difference_v=max(abs(v_values-split_v.values));
assert(profile_error<0.002 && total_error(1)<1e-7);
assert(difference_u(1)<1e-7 && difference_v(1)<1e-7);

% Volume integration of the exact exchange rate w gives the transfer to v.
real transfer=root_two*tanh(root_two/2);
matrix source_error=max(abs(first.sources+second.sources));
assert(source_error(1)<1e-9 && abs(first.integral+second.integral)<1e-9);
assert(abs(second.integral-transfer)<0.003);
assert(abs(first.balance)<1e-7 && abs(second.balance)<1e-7);
assert(abs(split_u.balance)<1e-7 && abs(split_v.balance)<1e-7);
display("Fully coupled steps and segregated sweeps",sol.iterations,split_sol.iterations);
display("Maximum nodal error against the exact profiles",profile_error);
display("Maximum solver differences for u and v",difference_u(1),difference_v(1));
display("Computed and exact transfer to v (m^3/s)",second.integral,transfer);
figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(field="u"));
axis([0,1,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Concentration u (dimensionless)");
subplot(1,2,2);
mpplot(sol,options(field="v"));
axis([0,1,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Concentration v (dimensionless)");
