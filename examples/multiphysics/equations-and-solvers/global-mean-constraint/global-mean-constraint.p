% With flux conditions alone the solution is undetermined up to a
% constant. Add one global unknown and one integral constraint.
record grid=cadmesh(cadrectangle(0,0,2,1),0.18);
record m=mpcomponent(mpmodel("Mean constraint"),"bar",grid);
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[2,0,0,2,1,0]));
m=mpunknown(m,"u",options(initial="0"));
m=mpunknown(m,"lambda",options(location="global",initial="0"));

% The end terms encode outward normal derivatives -1 and +1.
% The global multiplier balances the uniform source of three.
m=mpweak(m,"u",options(value="lambda-3",dx="u_x",dy="u_y"));
m=mpweak(m,"u",options(location="boundary",selection="left",value="1"));
m=mpweak(m,"u",options(location="boundary",selection="right",value="-1"));

% A global test function equals one. These two variants impose means
% of one and two on the same geometry with unchanged boundary data.
record low=mpweak(m,"lambda",options(value="u-1"));
record high=mpweak(m,"lambda",options(value="u-2"));
record first=mpweaksolve(low,options(method="newton"));
record second=mpweaksolve(high,options(method="newton"));
record multiplier=mpresult(second,"lambda");
record error_a=mpverify(first,"x");
record error_b=mpverify(second,"1+x");
assert(error_a.max_error<1e-8 && error_b.max_error<1e-8);
assert(abs(multiplier.values(1)-3)<1e-8);
assert(abs(second.integral-4)<1e-8);
display("Integrated field and multiplier",second.integral,multiplier.values(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(second);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Solution with mean two");
subplot(1,2,2);
% All nodes at the same x have the same value for this affine solution.
plot(first.points(:,1),first.values);
hold("on");
plot(second.points(:,1),second.values);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Mean 1","Mean 2",options(position=[0.23,0.80],columns=1,font_size=10));
xlabel("x (m)");
ylabel("Field value");
title("Changing the prescribed mean");
