% Four coordinates of a quaternion share one mesh and transport law.
% The right edge moves outwards. A relative drift redistributes the
% coordinates inside the domain while its exterior stays closed.
record grid=cadmesh(cadrectangle(0,0,1,1),0.14);
record m=mpcomponent(mpmodel("Quaternion transport"),"sheet",grid);
record sol=mpmovingtransport(m,options(times=linspace(0,1,9),
    x="0.25*t*x",y="0",algebra="H",initial=[1,-2,0.5,0.25],
    diffusion=0.04,relative_velocity=[0.12,0]));

% A unit initial volume makes the four amounts equal to the four
% initial coordinates. The mean of the i component falls to -1.6.
matrix amount=sol.bulk_inventory;
matrix mean_i=amount(:,2)./sol.quality_history(:,4);
assert(size(amount,2)==4 && abs(mean_i(end)+1.6)<1e-8);
for (idx=1:size(amount,1)) {
    assert(norm(amount(idx,:)-[1,-2,0.5,0.25])<1e-8);
}
display("Integrated coordinates in order 1,i,j,k",amount(end,:));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(coordinate=2));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
title("Local i coordinate");
subplot(1,2,2);
plot(sol.times,mean_i);
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Time (s)");
ylabel("Mean i coordinate");
title("Dilution by stretching");
