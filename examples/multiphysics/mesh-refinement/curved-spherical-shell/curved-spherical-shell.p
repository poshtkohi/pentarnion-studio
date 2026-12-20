% Compare geometric volume errors before measuring temperature errors.
% Add the harmonic term 10*x to reveal angular variation on the outer wall.
% It vanishes on the probe axis and integrates to zero on an ideal shell.
record shell=caddifference(cadsphere(0,0,0,1),cadsphere(0,0,0,0.5));
record flat=cadmesh(shell,0.30);
record grid=cadmesh(shell,0.30,options(geometry_order=2));
record m=mpcomponent(mpmodel("Harmonic shell"),"shell",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"faces","boundary");
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,initial=300));
m=mpboundary(m,"T","faces","fixed",options(value="260+40/sqrt(x*x+y*y+z*z)+10*x",unit="K"));
record study=mpstudy(m,"T",options(order=2,tolerance=1e-9));
record sol=mpsolve(study);
real faceted=abs(flat.measure/shell.volume-1);
real curved=abs(grid.measure/shell.volume-1);
assert(sol.geometry_order==2 && curved<faceted && curved<0.02);
display("Relative volume errors with straight and curved faces",faceted,curved);

% For the ideal shell the volume mean of 260+40/r is 260+360/7 K.
matrix radii=reshape(linspace(0.54,0.95,41),41,1);
matrix numerical=reshape(mpprobe(sol,[zeros(41,1),zeros(41,1),radii]),41,1);
matrix exact=260+40*(radii.^(-1));
matrix error_line=numerical-exact;
matrix worst=max(abs(error_line));
assert(worst(1)<2.0 && abs(mpaverage(sol)-(260+360/7))<1);
display("Maximum radial error (K) and mean (K)",worst(1),mpaverage(sol));
figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-48,elevation=24));
title("Shell temperature (K)");
subplot(1,2,2);
plot(radii,error_line);
plotstyle(options(context_visible=false,line_width=2,legend_visible=false));
xlabel("Radius (m)");
ylabel("Signed error (K)");
title("Error along the positive z axis");
