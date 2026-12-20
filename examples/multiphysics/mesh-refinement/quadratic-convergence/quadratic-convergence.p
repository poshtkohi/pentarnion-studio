% With a sinusoidal source the exact temperature is 300+sin(pi*x) K.
% Neither polynomial order can reproduce the exact solution everywhere.
record grid=cadmesh(cadrectangle(0,0,1,1),0.34);
record m=mpcomponent(mpmodel("Warm plate"),"plate",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpmaterial(m,"solid","body");
m=mpphysics(m,"heat_transfer","T",options(conductivity=1,source="pi*pi*sin(pi*x)",initial=300));
m=mpboundary(m,"T","left","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","right","fixed",options(value=300,unit="K"));
real expected=300+2/acos(-1);
record s1=mpstudy(m,"T",options(type="domains",order=1));
record s2=mpstudy(m,"T",options(type="domains",order=2));
record opts=options(refinement="uniform",min_levels=3,levels=3,field="T",quantity="mean");
record lin=mpconvergence(s1,opts);
record quad=mpconvergence(s2,opts);
matrix h1=lin.spatial_history;
matrix h2=quad.spatial_history;
matrix e1=abs(h1(:,4)-expected);
matrix e2=abs(h2(:,4)-expected);
assert(size(h1,1)==3 && size(h2,1)==3);
assert(e1(end)<e1(1) && e2(end)<e2(1) && e2(end)<e1(end));
display("P1 and P2 errors in the mean (K)",[e1,e2]);

% A separate run lets the mean temperature guide both mesh size and order.
record mixed=mpconvergence(s1,options(refinement="hp",indicator="goal",field="T",
    quantity="mean",levels=3,min_levels=3));
assert(size(mixed.hp_history,1)==3 && abs(mpaverage(mixed)-expected)<e1(1));
display("Level, P1 and P2 cells, splits, promotions, signed estimate",mixed.hp_history);
display("Error in hp mean (K)",abs(mpaverage(mixed)-expected));
figure(1);
clf();
subplot(1,2,1);
mpplot(mixed);
axis([0,1,0,1]);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Temperature after hp refinement (K)");
subplot(1,2,2);
plot(h1(:,1),log10(e1+1e-14));
hold("on");
plot(h2(:,1),log10(e2+1e-14));
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("P1","P2",options(location="southwest",columns=2,font_size=10));
xlabel("Uniform level");
ylabel("log10 absolute error (K)");
title("Error in mean temperature");
