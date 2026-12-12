syms x y real;
record curved_front=sympoly("discover_polynomial_connections",
    [x*(1-x);2*x*x*(1-x)-3*(y-x*x)],[x;y],options(kind="heteroclinic",graph_degree=2));
assert(curved_front.outcome=="verified" && curved_front.connection_type=="heteroclinic");
assert(curved_front.connection_count==1 && symzero(curved_front.value(2,2)-1)=="proved");
% The second search reconstructs the energy level and locates its turning point.
record loop=sympoly("discover_polynomial_connections",[y;x-3*x*x/2],[x;y],options(kind="homoclinic"));
assert(loop.outcome=="verified" && loop.connection_type=="homoclinic" && loop.connection_count==1);
display(curved_front.connections);
display(loop.connections);
% Exact Sturm isolation also locates both irrational Duffing turns.
record duffing=sympoly("discover_polynomial_connections",[y;x-x*x*x],[x;y],options(kind="homoclinic"));
assert(duffing.outcome=="verified" && duffing.connection_count==2);
