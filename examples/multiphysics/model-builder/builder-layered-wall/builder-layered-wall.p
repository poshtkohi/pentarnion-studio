% Pentarnion Model Builder 1
% Split the wall at x = 1 m and impose perfect thermal contact.
real k_right=4;
record wall=cadrectangle(0,0,2,1);
record layer=cadrectangle(0,0,1,1);
record shape=cadfragment(wall,layer);
record grid=cadmesh(shape,0.13);
record m=mpmodel("Two layers in series");
m=mpcomponent(m,"wall",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"hot","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"cold","boundary",options(box=[2,0,0,2,1,0]));
m=mpselect(m,"middle","interface",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"brick","left",options(conductivity=2,conductivity_unit="W/(m*K)"));
m=mpmaterial(m,"lining","right",options(conductivity=k_right,conductivity_unit="W/(m*K)"));
m=mpfield(m,"T","heat");
m=mpboundary(m,"T","hot","fixed",options(value=350,unit="K"));
m=mpboundary(m,"T","cold","fixed",options(value=290,unit="K"));
m=mpinterface(m,"T","middle","continuity");
record study=mpstudy(m,"T",options(tolerance=1e-11));
record sol=mpsolve(study);
% The two resistances per unit area add in series.
real q=60/(1/2+1/k_right);
matrix x_line=reshape(linspace(0,2,51),51,1);
matrix profile=reshape(mpprobe(sol,[x_line,0.5*ones(51,1)]),51,1);
matrix err=max(abs(sol.flux(:,1)-q));
assert(grid.interface_count>0 && sol.converged==1);
assert(abs(profile(26)-(350-q/2))<1e-6 && err(1)<1e-5);
display("Interface temperature (K)",profile(26));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis([0,2,0,1]);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Wall temperature (K)");
subplot(1,2,2);
plot(x_line,profile);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("x (m)");
ylabel("Temperature (K)");
title("Temperature through both layers");
