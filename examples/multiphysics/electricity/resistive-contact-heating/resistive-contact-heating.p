% Three cubes carry the same electrical current. Voltage jumps at
% their resistive junctions, while temperature is continuous.
record pair=cadfragment(cadbox(0,0,0,3,1,1),cadbox(0,0,0,1,1,1));
record shape=cadfragment(pair,cadbox(2,0,0,1,1,1));
record grid=cadmesh(shape,0.24);
assert(shape.solids==3 && grid.interface_count>0);
record m=mpcomponent(mpmodel("Heat at two contacts"),"bar",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,1]));
m=mpselect(m,"centre","region",options(box=[1,0,0,2,1,1]));
m=mpselect(m,"right","region",options(box=[2,0,0,3,1,1]));
m=mpselect(m,"lead","boundary",options(box=[0,0,0,0,1,1]));
m=mpselect(m,"ground","boundary",options(box=[3,0,0,3,1,1]));
m=mpselect(m,"first","interface",options(box=[1,0,0,1,1,1]));
m=mpselect(m,"second","interface",options(box=[2,0,0,2,1,1]));
m=mpmaterial(m,"metal_a","left");
m=mpmaterial(m,"metal_b","centre");
m=mpmaterial(m,"metal_c","right");

% Conductivities are in S/m and joint conductances in S/m^2.
m=mpphysics(m,"electric_currents","Va",options(selection="left",conductivity=2));
m=mpphysics(m,"electric_currents","Vb",options(selection="centre",conductivity=1));
m=mpphysics(m,"electric_currents","Vc",options(selection="right",conductivity=4));
m=mpboundary(m,"Va","lead","fixed",options(value=5,unit="V"));
m=mpboundary(m,"Vc","ground","fixed",options(value=0,unit="V"));
m=mptransfer(m,"first","Va","Vb","4*(Va-Vb)","A/m^2");
m=mptransfer(m,"second","Vb","Vc","2*(Vb-Vc)","A/m^2");

% Couple all three fields to one thermal field. Each electrical contact
% heats the shared face once. The thermal conductivity is 1 W/(m*K).
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,initial=300));
m=mpboundary(m,"T","lead","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","ground","fixed",options(value=300,unit="K"));
m=mpcouple(m,"joule_heating","Va","T");
m=mpcouple(m,"joule_heating","Vb","T");
m=mpcouple(m,"joule_heating","Vc","T");
record a=mpsolve(mpstudy(m,"Va,Vb,Vc,T",options(tolerance=1e-10)));
record heat=mpresult(a,"T");
real current=mpflux(a,"first");
matrix drop1=mpjump(a,"Va","Vb","first");
matrix drop2=mpjump(a,"Vb","Vc","second");
assert(abs(current-2)<1e-7);
assert(abs(current*drop1(1)-1)<1e-7 && abs(current*drop2(1)-2)<1e-7);
assert(abs(heat.joule_bulk-7)<1e-6 && abs(heat.joule_contact-3)<1e-6);
assert(abs(heat.joule_power-5*current)<1e-6 && abs(mpbalance(heat))<1e-6);

% Reactions are nonzero only at the two sinks. Test the split as well
% as the total to detect heat deposited at the wrong contact.
matrix coords=heat.points;
matrix axial=coords(:,1);
matrix removed_left=-sum((1-axial/3).*heat.reactions);
matrix removed_right=-sum((axial/3).*heat.reactions);
assert(abs(removed_left(1)-31/6)<1e-6 && abs(removed_right(1)-29/6)<1e-6);
display("Bulk, contacts and total (W)",heat.joule_bulk,heat.joule_contact,heat.joule_power);
display("Left and right heat sinks (W)",removed_left(1),removed_right(1));

% Integration of the piecewise heat equation gives a quadratic profile.
% A point load in this axial balance changes the slope at each contact.
matrix pos=reshape(0:0.125:3,25,1);
matrix past1=(pos-1+abs(pos-1))/2;
matrix past2=(pos-2+abs(pos-2))/2;
matrix exact=300+(31/6)*pos-pos.*pos-past1-past1.*past1-2*past2+1.5*(past2.*past2);
matrix line_pts=[pos,0.5*ones(25,1),0.5*ones(25,1)];
matrix computed=reshape(mpprobe(heat,line_pts),25,1);
matrix deviation=max(abs(computed-exact));
assert(deviation(1)<0.2);
display("Maximum sampled error (K)",deviation(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(heat);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-158,elevation=25));
title("Bar temperature (K)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(pos,exact);
hold("on");
plot(pos,computed);
hold("off");
legend("Analytical","Computed",options(position=[0.5,0.22],columns=1,font_size=10));
xlabel("Distance (m)");
ylabel("Temperature (K)");
title("Two heated junctions");
