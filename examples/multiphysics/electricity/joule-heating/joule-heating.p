% First solve for current. Then use the dissipated power to heat the strip.
% A uniform strip with equipotential ends has a spatially uniform current.
real voltage=2;
real sigma=10;
real thermal_k=2;
real length_m=mpconvert(2,"mm","m");
record grid=cadmesh(cadrectangle(0,0,2,1),0.065);
record m=mpmodel("Heated strip");
m=mpcomponent(m,"strip",grid,options(length_unit="mm",thickness=1,thickness_unit="mm"));
m=mpselect(m,"metal","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,0]));
m=mpmaterial(m,"film","metal");
m=mpproperty(m,"film","electrical_conductivity",sigma,"S/m");
m=mpproperty(m,"film","thermal_conductivity",thermal_k,"W/(m*K)");
m=mpfield(m,"V","electric");
m=mpboundary(m,"V","left","fixed",options(value=voltage,unit="V"));
m=mpboundary(m,"V","right","fixed",options(value=0,unit="V"));
record electrical=mpsolve(mpstudy(m,"V",options(tolerance=1e-11)));
real amps=0;
matrix points=electrical.points;
matrix supplies=electrical.reactions;
for (n=1:size(points,1)) {
    if (abs(points(n,1))<1e-12) { amps=amps+supplies(n,1); }
}

% Check the local Joule loss against V*I divided by the conducting volume.
% This transfer is valid only for a uniform source. No feedback into sigma.
real watts=voltage*amps;
real heating=watts/electrical.measure;
matrix current_density=electrical.flux;
matrix jx=current_density(:,1);
matrix jy=current_density(:,2);
matrix loss=(jx.*jx+jy.*jy)/sigma;
matrix worst_loss_error=max(abs(loss/heating-1));
assert(worst_loss_error(1)<1e-6);
assert(abs(watts-0.02)<1e-8 && abs(electrical.balance)<1e-8);

% Both ends are held at 300 K. The other edges have zero normal heat flux.
m=mpproperty(m,"film","heat_source",heating,"W/m^3");
m=mpfield(m,"T","heat");
m=mpboundary(m,"T","left","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
record thermal=mpsolve(mpstudy(m,"T",options(tolerance=1e-12)));
matrix kelvin=thermal.values;
matrix heat_supply=thermal.reactions;
matrix x_m=points(:,1);
matrix reference=300+heating*(x_m.*(length_m-x_m))/(2*thermal_k);
matrix worst_error=max(abs(kelvin-reference));
matrix total_reaction=sum(heat_supply);
real error_max=worst_error(1);
real removed=-total_reaction(1);
assert(error_max<0.03 && abs(removed-watts)<1e-8);
display("Joule power and extracted heat (W)",watts,removed);
display("Largest nodal error (K)",error_max);
figure(1);
clf();
subplot(1,2,1);
mpplot(electrical);
axis([0,0.002,0,0.001]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Potential (V)");
subplot(1,2,2);
mpplot(thermal);
axis([0,0.002,0,0.001]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Temperature (K)");
