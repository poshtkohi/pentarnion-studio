% A 200 micrometre channel carries a dilute solute between two reservoirs.
% The electric potential rises downstream, opposing the prescribed flow.
record grid=cadmesh(cadrectangle(0,0,200,100),6);
record m=mpcomponent(mpmodel("Microchannel"),"channel",grid,
    options(length_unit="um",thickness=100,thickness_unit="um"));
m=mpselect(m,"liquid","region");
m=mpselect(m,"inlet","boundary",options(box=[0,0,0,0,100,0]));
m=mpselect(m,"outlet","boundary",options(box=[200,0,0,200,100,0]));
m=mpmaterial(m,"water","liquid");

% An imposed 1 V rise gives an electric drift of -20 micrometres/s.
% The scalar mobility multiplies the negative potential gradient.
m=mpphysics(m,"electrostatics","phi",options(permittivity=7e-10));
m=mpboundary(m,"phi","inlet","fixed",options(value=0,unit="V"));
m=mpboundary(m,"phi","outlet","fixed",options(value=1,unit="V"));
m=mpphysics(m,"transport_diluted_species","c",options(diffusivity=1e-9,
    velocity_x=4e-5,mobility=4e-9,potential="phi"));
m=mpboundary(m,"c","inlet","fixed",options(value=1,unit="mol/m^3"));
m=mpboundary(m,"c","outlet","fixed",options(value=0,unit="mol/m^3"));
record result=mpsolve(mpstudy(m,"phi,c",options(tolerance=1e-9,absolute_tolerance=1e-23)));
record solute=mpresult(result,"c");

% Let s=x/L. The axial flux is constant, with Peclet number 4.
% Without electric drift the Peclet number would be 8.
matrix s=reshape(0:0.025:1,41,1);
matrix probe_points=[2e-4*s,5e-5*ones(41,1)];
matrix computed=reshape(mpprobe(solute,probe_points),41,1);
matrix theory=(1-exp(4*(s-1)))/(1-exp(-4));
matrix neutral=(1-exp(8*(s-1)))/(1-exp(-8));
matrix worst=max(abs(computed-theory));
matrix coordinates=solute.points;
matrix inlet_supply=sum((1-coordinates(:,1)/2e-4).*solute.reactions);
real predicted=1e-8*2e-5/(1-exp(-4));
assert(worst(1)<0.01 && computed(21)<neutral(21));
assert(abs(inlet_supply(1)/predicted-1)<0.01 && abs(mpbalance(solute))<1e-20);
display("Maximum profile error (mol/m^3)",worst(1));
display("Computed and analytical transfer (fmol/s)",inlet_supply(1)*1e15,predicted*1e15);

figure(1);
clf();
subplot(1,2,1);
mpplot(solute);
axis([0,2e-4,0,1e-4]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Solute (mol/m^3)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(200*s,computed);
hold("on");
plot(200*s,neutral);
hold("off");
legend("With drift","Flow only",options(position=[0.23,0.24],columns=1,font_size=10));
xlabel("Distance (micrometres)");
ylabel("Concentration (mol/m^3)");
title("Electric drift opposes flow");
