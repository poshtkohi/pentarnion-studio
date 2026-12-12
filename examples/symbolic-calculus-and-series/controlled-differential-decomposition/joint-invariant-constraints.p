% Joint invariant constraints for a rational control-affine ODE.
syms x y z t real;
record invariant = sympoly("differential_decompose",[y^2-1;0;0],[x;y;z],
    options(constraint=x,time=t,control_fields=[0,0;0,0;1/(z+2),t]));
assert(invariant.complete==1 && invariant.component_count==2 && invariant.control_count==2);
assert(symzero(invariant.domain_factor-z-2)=="proved");
mathdisplay(invariant.value);

% The drift forces x=0 when y=0. The input makes that branch impossible.
record zero_input = sympoly("differential_decompose",[0;x],[x;y],options(constraint=y));
assert(zero_input.complete==1 && zero_input.component_count==1 && zero_input.control_count==0);
record driven = sympoly("differential_decompose",[0;x],[x;y],
    options(constraint=y,control_fields=symexactmatrix("[1;0]")));
assert(driven.complete==1 && driven.outcome=="no_admissible_branch");
display(driven.outcome);

% The control expression cancels, but its source pole is still excluded.
record guarded = sympoly("differential_decompose",[y;1],[x;y],
    options(constraints=[x-t^2/2;y-t],time=t,control_fields=[z/z-1;0],parameters=z));
assert(guarded.complete==1 && guarded.component_count==1 && guarded.control_count==1);
assert(symzero(guarded.domain_factor-z)=="proved");
mathdisplay(guarded.value);
