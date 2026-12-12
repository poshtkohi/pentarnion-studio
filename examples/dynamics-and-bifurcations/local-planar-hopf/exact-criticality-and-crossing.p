syms x y mu real;
symbolic_matrix initial=symexactmatrix("[0;0]");
record stable=sympoly("certify_planar_hopf",
    [mu*x-y-(x^2+y^2/2)*x;2*x+mu*y-(x^2+y^2/2)*y],[x;y],
    options(parameter=mu,point=initial,parameter_value=0));
assert(stable.hopf_certified==1 && stable.criticality=="supercritical");
assert(stable.cycle_stability=="stable" && stable.cycle_parameter_direction==1);
assert(symzero(stable.value(1,1)-2)=="proved");
assert(symzero(stable.value(1,3)+1)=="proved");
mathdisplay(stable.value);

% Following the moving equilibrium x=mu, y=0 gives a different crossing
% derivative from holding x and y fixed.
record moving=sympoly("certify_planar_hopf",
    [-y+x*(x-mu)-(x-mu)*((x-mu)^2+y^2);x-mu+x*y-y*((x-mu)^2+y^2)],[x;y],
    options(parameter=mu,point=initial,parameter_value=0));
assert(moving.hopf_certified==1 && symzero(moving.value(1,2)-1)=="proved");

record unstable=sympoly("certify_planar_hopf",[mu*x-y+x^2+x*y;x+mu*y],[x;y],
    options(parameter=mu,point=initial,parameter_value=0));
assert(unstable.criticality=="subcritical" && unstable.cycle_parameter_direction==-1);
assert(symzero(8*unstable.value(1,3)-1)=="proved");

record degenerate=sympoly("certify_planar_hopf",[mu^2*x-y-(x^2+y^2)*x;x+mu^2*y-(x^2+y^2)*y],[x;y],
    options(parameter=mu,point=initial,parameter_value=0));
assert(degenerate.hopf_status=="degenerate_crossing" && degenerate.hopf_certified==0);
