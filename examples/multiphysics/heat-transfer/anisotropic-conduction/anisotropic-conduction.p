% The conductivity tensor has off-diagonal terms. A gradient in both
% directions can therefore carry heat strictly along the horizontal axis.
record mesh=cadmesh(cadrectangle(0,0,1,1),0.12);
record m=mpcomponent(mpmodel("Anisotropic conduction"),"plate",mesh);
m=mpselect(m,"west","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"east","boundary",options(box=[1,0,0,1,1,0]));
m=mpunknown(m,"T",options(unit="K",initial="300"));
m=mplaw(m,"k",options(unit="W/(m*K)",expected_unit="W/(m*K)",values=[4,1,1,2]));

% The equation uses both rows of the tensor. Leave top and bottom
% unforced to impose zero normal heat flux on those edges.
m=mpweak(m,"T",options(value="0",dx="k_11*T_x+k_12*T_y",dy="k_21*T_x+k_22*T_y"));
m=mpessential(m,"T","west","300-10*y");
m=mpessential(m,"T","east","320-10*y");
record s=mpweaksolve(m,options(method="newton"));

% The exact gradient is (20,-10) K/m. Fourier's law then gives (-70,0)
% W/m^2. An isotropic interpretation would violate the unforced edges.
record error_report=mpverify(s,"300+20*x-10*y");
assert(error_report.max_error<1e-6 && error_report.l2_error<1e-6);
matrix vertical=reshape(linspace(0,1,41),41,1);
matrix cut=mpprobe(s,[0.5*ones(41,1),vertical]);
assert(abs(cut(1)-cut(end)-10)<1e-6);
display("Largest temperature error (K)",error_report.max_error);
display("Drop from bottom to top (K)",cut(1)-cut(end));

figure(1);
clf();
subplot(1,2,1);
mpplot(s);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Temperature (K)");
subplot(1,2,2);
plot(vertical,cut);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Height (m)");
ylabel("Temperature (K)");
title("Vertical cut at x = 0.5 m");
