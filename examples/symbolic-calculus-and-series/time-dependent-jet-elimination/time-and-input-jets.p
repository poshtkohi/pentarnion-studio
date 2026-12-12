% Forced dynamics x'=t*u with the moving observation y=t*x.
syms x t u du ddu y dy ddy real;
record clocked = sympoly("differential_eliminate",[t*u;t*x],x,
    options(time=t,jets=[y,dy,ddy],input_jets=[u,du,ddu],
        verify_relations=[t*dy-y-t^3*u;ddy-3*t*u-t^2*du;ddy-2*t*u-t^2*du]));
assert(clocked.outcome=="certified_relations" && clocked.time_symbol=="t");
assert(clocked.verified_relation_count==2 && clocked.nonzero_residual_count==1);
record implied = sympoly("reduce",ddy-3*t*u-t^2*du,[t;u;du;ddu;y;dy;ddy],
    options(rhs=clocked.value));
assert(symzero(implied.value)=="proved");
mathdisplay(clocked.value);
display(clocked.checked_relations);

% A moving branch is invariant under x'=1, using D(x-t)=1-1.
record branch = sympoly("differential_eliminate",[1;x],x,
    options(time=t,jets=[y,dy],branch=x-t,verify_relations=[y-t;dy-1]));
assert(branch.branch_status=="verified_invariant_branch" && branch.verified_relation_count==2);

% The rational observation y=x/t retains t!=0 during projection.
record pole = sympoly("differential_eliminate",[0;x/t],x,
    options(time=t,jets=[y,dy],verify_relations=t*dy+y));
assert(pole.verified_relation_count==1 && pole.domain_conditions!="[]");
