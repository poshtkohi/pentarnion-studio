% The two layers share an interface at x=1. They have independent traces.
% The left layer generates heat. The contact and the right layer remove it.
record shape=cadfragment(cadrectangle(0,0,2,1),cadrectangle(0,0,1,1));
record grid=cadmesh(shape,0.27);
record m=mpcomponent(mpmodel("Thermal resistance"),"plate",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"hot","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"cold","boundary",options(box=[2,0,0,2,1,0]));
m=mpselect(m,"wall","interface");
m=mpmaterial(m,"first","left");
m=mpmaterial(m,"second","right");
m=mpphysics(m,"heat_transfer","Ta",options(selection="left",conductivity=1,source=4,initial=320));
m=mpphysics(m,"heat_transfer","Tb",options(selection="right",conductivity=2,initial=310));
m=mpboundary(m,"Ta","hot","fixed",options(value=333,unit="K"));
m=mpboundary(m,"Tb","cold","fixed",options(value=300,unit="K"));
m=mptransfer(m,"wall","Ta","Tb","0.5*(Ta-Tb)","W/m^2");
record study=mpstudy(m,"Ta,Tb",options(tolerance=1e-8));
record first=mpsolve(study,options(spatial_adaptive=true,max_refinements=3,
    spatial_rtol=1e-7,max_elements=8000,indicator="combined",
    field="Ta",quantity="mean"));
matrix history=first.spatial_history;
assert(first.spatial_levels>=2 && history(end,2)>history(1,2));
display("Cells, unknowns and mean",history(:,2:4));
display("Spatial stopping reason",first.spatial_status);
record second=mpresult(first,"Tb");

% Analytical interface flux is 10 W/m^2. The two traces differ by 20 K.
matrix jump=mpjump(first,"Ta","Tb","wall");
matrix err=max(abs(jump-20));
assert(err(1)<0.3 && abs(mpbalance(first))<1e-7 && abs(mpbalance(second))<1e-7);
assert(abs(first.measure-1)<1e-10 && abs(second.measure-1)<1e-10);
display("Maximum error in the temperature jump (K)",err(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(first);
axis([0,1,0,1]);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Heated layer (K)");
subplot(1,2,2);
matrix left_x=reshape(linspace(0,1,21),21,1);
matrix right_x=left_x+1;
matrix left_T=mpprobe(first,[left_x,0.5*ones(21,1)]);
matrix right_T=mpprobe(second,[right_x,0.5*ones(21,1)]);
plot(left_x,left_T);
hold("on");
plot(right_x,right_T);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Left","Right",options(location="northeast",columns=1,font_size=10));
xlabel("Position (m)");
ylabel("Temperature (K)");
title("Two traces at x = 1 m");
