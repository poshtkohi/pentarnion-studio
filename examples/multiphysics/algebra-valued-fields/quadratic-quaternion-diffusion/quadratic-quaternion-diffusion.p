% Quaternion-valued diffusion and rotation with an insulated boundary.
% In the order 1,i,j,k all four initial coordinates equal 1+0.5*cos(pi*x).
record grid=cadmesh(cadrectangle(0,0,1,1),0.3);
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
record study=mpstudy(m,"q",options(order=2,type="transient",method="bdf",end_time=1,
    output_times=linspace(0,1,21),rtol=1e-8,atol=1e-10));
record sol=mpsolve(study);

% Independently evaluate the exact final rotation using Hamilton products.
algebra H=builtin_algebra("quaternion");
element<H> n=(2*H.i+H.j)/sqrt(5);
element<H> initial_q=H.one+H.i+H.j+H.k;
element<H> rotated=(cos(1)+n*sin(1))*initial_q;
matrix amplitude=1+0.5*exp(-0.1*acos(-1)^2)*cos(acos(-1)*sol.points(:,1));
matrix expected=amplitude*[coeff(rotated,0),coeff(rotated,1),coeff(rotated,2),coeff(rotated,3)];
matrix error_max=max(max(abs(sol.values-expected)));
assert(sol.width==4 && sol.order==2 && error_max(1)<0.02);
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
% A pure quaternion generator preserves the norm of the integrated state.
matrix inventory=sol.stored;
matrix norm_squared=inventory(:,1).^2+inventory(:,2).^2+inventory(:,3).^2+inventory(:,4).^2;
matrix drift=max(abs(norm_squared/norm_squared(1)-1));
assert(drift(1)<1e-5);
display("Relative drift of the squared integrated norm",drift(1));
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
