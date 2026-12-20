% Three 1 m cubes carry current in series. Two resistive contacts
% allow distinct limiting values of potential on either side.
record pair=cadfragment(cadbox(0,0,0,3,1,1),cadbox(0,0,0,1,1,1));
record shape=cadfragment(pair,cadbox(2,0,0,1,1,1));
record grid=cadmesh(shape,0.32);
assert(shape.solids==3 && grid.interface_count>0);
record m=mpcomponent(mpmodel("Series resistance"),"bar",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,1]));
m=mpselect(m,"centre","region",options(box=[1,0,0,2,1,1]));
m=mpselect(m,"right","region",options(box=[2,0,0,3,1,1]));
m=mpselect(m,"lead","boundary",options(box=[0,0,0,0,1,1]));
m=mpselect(m,"ground","boundary",options(box=[3,0,0,3,1,1]));
m=mpselect(m,"first","interface",options(box=[1,0,0,1,1,1]));
m=mpselect(m,"second","interface",options(box=[2,0,0,2,1,1]));

m=mpmaterial(m,"metal_a","left",options(conductivity=2,conductivity_unit="S/m"));
m=mpmaterial(m,"metal_b","centre",options(conductivity=1,conductivity_unit="S/m"));
m=mpmaterial(m,"metal_c","right",options(conductivity=4,conductivity_unit="S/m"));
m=mpfield(m,"Va","electric",options(selection="left"));
m=mpfield(m,"Vb","electric",options(selection="centre"));
m=mpfield(m,"Vc","electric",options(selection="right"));
m=mpboundary(m,"Va","lead","fixed",options(value=5,unit="V"));
m=mpboundary(m,"Vc","ground","fixed",options(value=0,unit="V"));
m=mptransfer(m,"first","Va","Vb","4*(Va-Vb)","A/m^2");
m=mptransfer(m,"second","Vb","Vc","2*(Vb-Vc)","A/m^2");
record a=mpsolve(mpstudy(m,"Va,Vb,Vc",options(type="domains",tolerance=1e-10)));
record b=mpresult(a,"Vb");
record c=mpresult(a,"Vc");

% The total resistance is 0.5+0.25+1+0.5+0.25 = 2.5 ohms.
% Normal fluxes have opposite signs on adjacent sides.
real current=mpflux(a,"first");
assert(abs(current-2)<1e-7 && abs(mpflux(b,"first")+current)<1e-7);
assert(abs(mpflux(b,"second")-current)<1e-7 && abs(mpflux(c,"ground")-current)<1e-7);
matrix drop1=mpjump(a,"Va","Vb","first");
matrix drop2=mpjump(a,"Vb","Vc","second");
matrix err1=max(abs(drop1-0.5));
matrix err2=max(abs(drop2-1));
assert(err1(1)<1e-7 && err2(1)<1e-7);
assert(abs(mpaverage(b)-2.5)<1e-7 && abs(mpbalance(b))<1e-7);
display("Current (A) and equivalent resistance (ohms)",current,5/current);
display("Contact drops (V)",drop1(1),drop2(1));

% Each layer has a linear potential profile. Extract the end values
% from the corresponding trace, including both sides of each contact.
matrix v1=mptrace(a,"first");
matrix v2=mptrace(b,"first");
matrix v3=mptrace(b,"second");
matrix v4=mptrace(c,"second");
matrix positions=[0;1;1;2;2;3];
matrix profile=[5;v1(1);v2(1);v3(1);v4(1);0];
matrix error_max=max(abs(profile-[5;4;3.5;1.5;0.5;0]));
assert(error_max(1)<1e-7);

figure(1);
clf();
subplot(1,2,1);
mpplot(b);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-135,elevation=20));
title("Middle layer (V)");
subplot(1,2,2);
plot(positions,profile);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("x (m)");
ylabel("Potential (V)");
title("Two contact drops");
