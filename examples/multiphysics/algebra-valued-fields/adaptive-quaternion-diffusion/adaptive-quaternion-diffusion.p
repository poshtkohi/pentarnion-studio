% Quaternion-valued diffusion and rotation with an insulated boundary.
% In the order 1,i,j,k all four initial coordinates equal 1+0.5*cos(pi*x).
record grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record m=mpcomponent(mpmodel("Quaternion diffusion"),"domain",grid);
m=mpselect(m,"body","region");
m=mpmaterial(m,"medium","body");
m=mpparameter(m,"omega",1/sqrt(5),"1/s");
m=mpfield(m,"q","equation",options(type="algebra",algebra="H",width=4,
    unit="1",source_unit="1/s",initial="1+0.5*cos(pi*x)",capacity=1,capacity_unit="1"));

% Left multiplication by (2*i+j)/sqrt(5) couples the four coordinates.
m=mpequation(m,"q",options(coordinate=1,diffusion="0.1",source="-omega*(2*q_2+q_3)"));
m=mpequation(m,"q",options(coordinate=2,diffusion="0.1",source="omega*(2*q_1+q_4)"));
m=mpequation(m,"q",options(coordinate=3,diffusion="0.1",source="omega*(q_1-2*q_4)"));
m=mpequation(m,"q",options(coordinate=4,diffusion="0.1",source="omega*(2*q_3-q_2)"));
record study=mpstudy(m,"q",options(type="transient",method="bdf",end_time=1,
    output_times=linspace(0,1,21),rtol=1e-8,atol=1e-10));
record sol=mpsolve(study,options(spatial_adaptive=true,max_refinements=2,
    spatial_rtol=1e-5,max_elements=8000,indicator="recovery",
    field="q",quantity="maximum",coordinate=3));
matrix history=sol.spatial_history;
assert(sol.spatial_levels>=2 && history(end,2)>history(1,2));
display("Cells, unknowns and maximum",history(:,2:4));
display("Spatial stopping reason",sol.spatial_status);

% Independently evaluate the exact final rotation using Hamilton products.
algebra H=builtin_algebra("quaternion");
element<H> n=(2*H.i+H.j)/sqrt(5);
element<H> initial_q=H.one+H.i+H.j+H.k;
element<H> rotated=(cos(1)+n*sin(1))*initial_q;
matrix amplitude=1+0.5*exp(-0.1*acos(-1)^2)*cos(acos(-1)*sol.points(:,1));
matrix expected=amplitude*[coeff(rotated,0),coeff(rotated,1),coeff(rotated,2),coeff(rotated,3)];
matrix error_max=max(max(abs(sol.values-expected)));
assert(sol.width==4 && error_max(1)<0.08);
display("Largest error over four coordinates",error_max(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(coordinate=3));
axis([0,1,0,1]);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("j coordinate at 1 s");
subplot(1,2,2);
matrix inventory=sol.stored;
plot(sol.times,inventory(:,1));
hold("on");
plot(sol.times,inventory(:,2));
plot(sol.times,inventory(:,3));
plot(sol.times,inventory(:,4));
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("1","i","j","k",options(position=[0.35,0.19],columns=2,font_size=10));
xlabel("Time (s)");
ylabel("Integrated coordinate (m^3)");
title("Integrated quaternion");
