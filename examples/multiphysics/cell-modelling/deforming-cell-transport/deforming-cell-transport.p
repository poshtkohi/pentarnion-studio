% A model cell expands along x and contracts along z.
% Dimensions and exchange coefficients are illustrative SI values.
record grid=cadmesh(cadsphere(0,0,0,1),0.48);
record m=mpcomponent(mpmodel("Cell and membrane"),"cell",grid);
record sol=mpmovingtransport(m,options(times=linspace(0,1,6),
    x="0.20*t*x",y="0",z="-0.10*t*z",
    initial="1+0.4*x",surface_initial=0,
    diffusion=0.08,surface_diffusion=0.02,
    adsorption=0.10,desorption=0.04));

% The membrane receives exactly what the volume loses.
matrix bulk=sol.bulk_inventory;
matrix bound=sol.surface_inventory;
matrix total=bulk+bound;
assert(bound(end)>0 && bulk(end)<bulk(1));
assert(norm(total-total(1))<1e-7 && norm(sol.balance_history)<1e-7);
display("Initial amount, final bulk and bound amounts (mol)",total(1),bulk(end),bound(end));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="surface",coordinate=1));
plotstyle(options(context_visible=false,legend_visible=false));
title("Bound tracer (mol/m^2)");
subplot(1,2,2);
plot(sol.times,bulk);
hold("on");
plot(sol.times,bound);
plot(sol.times,total);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Bulk","Bound","Total",options(position=[0.35,0.45],columns=1,font_size=10));
xlabel("Time (s)");
ylabel("Amount (mol)");
title("Tracer exchange");
