% Project a real solution set to the parameter x.
syms x y z real;
record fibre=sympredicate("eq",y^2,x^2-2);
record exterior=symfeasible(fibre,options(),options(parameter=x,exists=y));
assert(exterior.coverage=="complete_real_quantifier_projection");
assert(exterior.projection_complete==1 && exterior.region_count==2);
display("The existential set has two closed endpoints at the roots of x^2-2.");
display(exterior.regions);

% Reversing the nested quantifiers changes the result.
record relation=sympredicate("eq",z^2,y^2+x);
record first=symfeasible(relation,options(),options(parameter=x,outer=options(forall=y),inner=options(exists=z)));
record reversed=symfeasible(relation,options(),options(parameter=x,outer=options(exists=z),inner=options(forall=y)));
assert(first.projection_complete==1 && first.regions=="[0, +inf)");
assert(reversed.projection_complete==1 && reversed.status=="contradictory");
display(first.regions);

% This chart shows one representative per exact CAD cell, including boundaries.
% The horizontal coordinate is rounded for the plot. The certified endpoints are in exterior.data.
matrix samples=exterior.region_samples;
figure(1,"Name","Truth at exact projected cell samples");
bar(samples(:,1),samples(:,2),options(width=0.15));
xlabel("Free parameter x");
ylabel("Projected truth");
title("Existence of a real y with y squared equal to x squared minus 2");

% Project the unit sphere to the (x,y) plane and certify the disk's connectivity.
record sphere=sympredicate("eq",x^2+y^2+z^2,1);
record disk=symfeasible(sphere,options(),options(parameters=[x;y],exists=z));
assert(disk.parameter_dimension==2 && disk.projection_complete==1);
assert(disk.region_connectivity_complete==1 && disk.region_count==1);
display(disk.regions);
display("Representative parameter plane cells (x, y, projected truth):");
display(disk.region_samples);
