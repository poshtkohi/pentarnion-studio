% Conductivity depends on the local temperature. The three samples
% define a smooth maximum at 320 K with shape-preserving cubic interpolation.
record mesh=cadmesh(cadrectangle(0,0,1,1),0.12);
record m=mpcomponent(mpmodel("Tabulated conductivity"),"strip",mesh);
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpunknown(m,"T",options(unit="K",initial="320"));
m=mplaw(m,"k",options(input="T",unit="mW/(m*K)",expected_unit="W/(m*K)",
    temperatures=[300,320,340],samples=[1000,3000,1000],
    interpolation="pchip",extrapolation="constant"));

% A distributed sink on the left balances heating on the right.
% The volumetric source is 640*x-320 W/m^3. The weak residual subtracts it.
m=mpweak(m,"T",options(value="320-640*x",dx="k*T_x",dy="k*T_y"));
m=mpessential(m,"T","left",300);
m=mpessential(m,"T","right",340);
record s=mpweaksolve(m,options(method="newton"));

% These data give k(T)=3-(T-320)^2/200 in SI units over this interval.
% The exact temperature is 300+40*x. Sample the computed centreline
% and use the independent polynomial to reconstruct the conductivity.
record error_report=mpverify(s,"300+40*x");
assert(error_report.max_error<1e-5 && error_report.l2_error<1e-5);
matrix along=reshape(linspace(0,1,41),41,1);
matrix cut=mpprobe(s,[along,0.5*ones(41,1)]);
matrix delta=cut-320;
matrix conductivity=3-delta.*delta/200;
assert(abs(conductivity(21)-3)<1e-5);
display("Largest temperature error (K)",error_report.max_error);
display("Centre conductivity (W/(m K))",conductivity(21));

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
plot(along,conductivity);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Position (m)");
ylabel("Conductivity (W/(m K))");
title("Conductivity along the strip");
