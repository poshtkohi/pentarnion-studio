% A real and an imaginary exponential-mode difference contribute on different rays.
symbolic_matrix modes=symexactmatrix("[1,0;0,1;0,0]");
symbolic_matrix forcing=symexactmatrix("[2,-1;0,1]");
symbolic_matrix real_ray=symexactmatrix("[1,0]");
symbolic_matrix diagonal_ray=symexactmatrix("[1,1]");
record jump=symadvanced("irregular_stokes_connection",modes,forcing,options(split=2,direction=real_ray));
assert(jump.outcome=="enclosed" && jump.active_entries==1 && jump.matrix_order==3);
assert(symzero(jump.jump_real(1,3)-1)=="proved");
assert(symtruth(sympredicate("gt",jump.value(3,3)-symexact("6283/1000")))=="true");
assert(symtruth(sympredicate("lt",jump.value(3,4)-symexact("6284/1000")))=="true");

% At pole rank two, the ray 1+i maps to the positive imaginary ray.
record rank_two=symadvanced("irregular_stokes_connection",modes,forcing,
    options(split=2,direction=diagonal_ray,pole_rank=2));
assert(rank_two.outcome=="enclosed" && rank_two.active_entries==1 && rank_two.pole_rank==2);
assert(symzero(rank_two.jump_imaginary(2,3)-1)=="proved");
assert(symtruth(sympredicate("gt",rank_two.value(6,1)+symexact("6284/1000")))=="true");
assert(symtruth(sympredicate("lt",rank_two.value(6,2)+symexact("6283/1000")))=="true");

record inverse_jump=symadvanced("irregular_stokes_connection",modes,forcing,
    options(split=2,direction=real_ray,orientation=-1));
assert(symzero(inverse_jump.jump_real(1,3)+1)=="proved");

% N(s)=s-1 cancels the real Borel pole.
symbolic_matrix removable=symexactmatrix("[-1,1;0,0]");
record identity_jump=symadvanced("irregular_stokes_connection",modes,removable,
    options(split=2,direction=real_ray));
assert(identity_jump.active_entries==0 && identity_jump.outcome=="enclosed");
display(jump.text);
display(rank_two.text);
