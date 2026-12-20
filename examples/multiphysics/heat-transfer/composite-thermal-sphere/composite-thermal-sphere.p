% A heated sphere of radius 0.5 m surrounded by a coating out to 1 m.
% Solve on the intact mesh. The cutaway below is only for display.
record inner_ball=cadsphere(0,0,0,0.5);
record outer_ball=cadsphere(0,0,0,1);
record shape=cadfragment(outer_ball,inner_ball);
record grid=cadmesh(shape,0.135);
% Find the smaller of two concentric regions from their x extents.
% CAD group tags may change when the mesh is regenerated.
matrix regions=cadgroups(grid,"region");
assert(size(regions,1)==2 && grid.interface_count>0 && grid.min_quality>0);
real core_tag=regions(1,1);
real shell_tag=regions(2,1);
if (regions(1,6)>regions(2,6)) {
    core_tag=regions(2,1);
    shell_tag=regions(1,1);
}

record m=mpcomponent(mpmodel("Heated sphere"),"solid",grid);
m=mpselect(m,"core","region",options(tags=core_tag));
m=mpselect(m,"shell","region",options(tags=shell_tag));
m=mpselect(m,"joint","interface");
m=mpselect(m,"skin","boundary");
m=mpmaterial(m,"hot_solid","core",options(conductivity=1,conductivity_unit="W/(m*K)"));
m=mpmaterial(m,"coating","shell",options(conductivity=4,conductivity_unit="W/(m*K)"));

% The two temperature fields are independent at the joint.
m=mpfield(m,"Tc","heat",options(selection="core",initial=300));
m=mpfield(m,"Ts","heat",options(selection="shell",initial=300));
m=mpequation(m,"Tc",options(source="96"));
m=mptransfer(m,"joint","Tc","Ts","8*(Tc-Ts)","W/m^2");
m=mpboundary(m,"Ts","skin","fixed",options(value=300,unit="K"));
% The coating starts at equilibrium. Heat from the core drives it.
record sol=mpsolve(mpstudy(m,"Tc,Ts",options(type="domains",tolerance=1e-10)));
record shell=mpresult(sol,"Ts");

% In the true spheres the heat flux leaving the core is 16 W/m^2.
% At r=0.5 m this gives a jump of 2 K. The exact centre is at 307 K.
% Probe a set of (x,y,z) points in each field, one point per row.
matrix core_profile=mpprobe(sol,[0,0,0;0,0,0.1;0,0,0.2;0,0,0.3;0,0,0.4;0,0,0.5]);
matrix shell_profile=mpprobe(shell,[0,0,0.5;0,0,0.6;0,0,0.7;0,0,0.8;0,0,0.9;0,0,1]);
assert(size(core_profile,2)==6 && size(shell_profile,2)==6);
matrix jump=mpjump(sol,"Tc","Ts","joint");
matrix jump_error=max(abs(jump-2));
matrix removed=sum(shell.reactions);
real produced=96*sol.measure;
assert(abs(core_profile(1)-307)<0.5 && jump_error(1)<0.6);
assert(abs(produced+removed(1))<1e-6);
assert(abs(mpbalance(sol))<1e-6 && abs(mpbalance(shell))<1e-6);
display("Centre temperature and maximum jump error (K)",core_profile(1),jump_error(1));
display("Computed and analytical heating (W)",produced,16*acos(-1));

% Two samples at r=0.5 resolve the finite temperature jump.
matrix r=[0;0.1;0.2;0.3;0.4;0.5;0.5;0.6;0.7;0.8;0.9;1];
matrix exact=zeros(12,1);
matrix simulated=zeros(12,1);
for (n=1:12) {
    if (n<=6) {
        exact(n)=307-16*r(n)^2;
        simulated(n)=core_profile(n);
    } else {
        exact(n)=300+(1/r(n)-1);
        simulated(n)=shell_profile(n-6);
    }
}
matrix profile_error=max(abs(simulated-exact));
assert(profile_error(1)<0.5);
display("Maximum sampled error (K)",profile_error(1));

% Reveal the inner ball through a cutaway of the coating.
record layer=caddifference(outer_ball,inner_ball);
record opening=cadbox(0,-1.1,-1.1,1.1,2.2,2.2);
record view_part=cadfragment(caddifference(layer,opening),inner_ball);
figure(1);
clf();
subplot(1,2,1);
cadplot(view_part,0.21);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1));
figcamera(1,1,options(azimuth=-45,elevation=22));
title("Core and coating");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(r,exact);
hold("on");
plot(r,simulated);
hold("off");
legend("Analytical","Computed",options(location="northeast",columns=1,font_size=10));
xlabel("Radius (m)");
ylabel("Temperature (K)");
title("Temperature across the joint");
