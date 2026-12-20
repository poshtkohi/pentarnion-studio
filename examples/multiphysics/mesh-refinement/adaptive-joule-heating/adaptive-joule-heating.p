% Across this unit square the conductivity grows from 1 to 5 S/m.
% The terminal voltage fixes a uniform electric field of 2 V/m.
record grid=cadmesh(cadrectangle(0,0,1,1),0.23);
record m=mpcomponent(mpmodel("Graded conductor"),"sheet",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"supply","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"ground","boundary",options(box=[1,0,0,1,1,0]));
m=mpselect(m,"bottom","boundary",options(box=[0,0,0,1,0,0]));
m=mpselect(m,"top","boundary",options(box=[0,1,0,1,1,0]));
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"electric_currents","V",options(conductivity="1+4*y"));
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,initial=300));
m=mpboundary(m,"V","supply","fixed",options(value=2,unit="V"));
m=mpboundary(m,"V","ground","fixed",options(value=0,unit="V"));
m=mpboundary(m,"T","bottom","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","top","fixed",options(value=300,unit="K"));
m=mpcouple(m,"joule_heating","V","T");
record study=mpstudy(m,"V,T",options(tolerance=1e-10));
% Track absolute peak changes in kelvin and relative changes in the two fields.
record potential=mpsolve(study,options(spatial_adaptive=true,max_refinements=4,
    spatial_atol=0.015,spatial_rtol=0,field_rtol=5e-5,max_elements=8000,indicator="residual",
    field="T",quantity="maximum"));
matrix history=potential.spatial_history;
assert(potential.spatial_levels>=2 && history(end,2)>history(1,2));
assert(potential.spatial_converged==1 && history(end,5)<=0.015);
display("Cells, unknowns and maximum",history(:,2:4));
display("Spatial stopping reason",potential.spatial_status);
record heat=mpresult(potential,"T");

% Heat release is 4+16*y W/m^3 and the plate is one metre thick.
% Integrate -T''=4+16*y twice and use the two 300 K boundaries.
matrix y=heat.points(:,2);
matrix reference=300+(14/3)*y-2*y.*y-(8/3)*y.*y.*y;
matrix err=max(abs(heat.values-reference));
matrix voltage_error=max(abs(potential.values-2*(1-potential.points(:,1))));
assert(voltage_error(1)<1e-7 && abs(heat.joule_power-12)<1e-6);
assert(abs(mpbalance(heat))<1e-6 && err(1)<0.05);
display("Electrical power (W) and maximum nodal error (K)",heat.joule_power,err(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(heat);
axis([0,1,0,1]);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Temperature in the sheet (K)");
subplot(1,2,2);
matrix y_line=linspace(0,1,41);
matrix sampled=mpprobe(heat,[0.5*ones(41,1),reshape(y_line,41,1)]);
matrix exact=300+(14/3)*y_line-2*y_line.*y_line-(8/3)*y_line.*y_line.*y_line;
plot(y_line,abs(sampled-exact));
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Transverse position (m)");
ylabel("Absolute error (K)");
title("Error along the centreline");
