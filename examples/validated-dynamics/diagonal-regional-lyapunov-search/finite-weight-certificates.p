syms x y real;
symbolic lower=symexact("-1/2");
symbolic upper=symexact("1/2");

% The first weight is too small. The second constructs a symmetric-box witness.
record cubic=sympoly("search_diagonal_lyapunov",-x+x^3,x,options(weights=symexactmatrix("[1/2;1;2]"),equilibrium=0,lower=lower,upper=upper,level="1/8",positive_margin=1,decrease_margin="3/2"));
assert(cubic.outcome=="certified_invariant_attracting_sublevel");
assert(cubic.selected_candidate==2 && cubic.candidates_tested==2 && cubic.candidates_total==3);
assert(cubic.positive_identity_verified==1 && cubic.decrease_identity_verified==1);
mathdisplay(cubic.value(1));
display(cubic.search_log);
display(cubic.certificate_options);

% The equilibrium can be translated and the box can have asymmetric axes.
record translated=sympoly("search_diagonal_lyapunov",[1-x;-1-y],[x;y],options(weights=symexactmatrix("[2,3]"),equilibrium=symexactmatrix("[1;-1]"),lower=symexactmatrix("[0;-3]"),upper=symexactmatrix("[3;0]"),level="1/2",positive_margin=1,decrease_margin=2));
assert(translated.selected_candidate==1 && translated.decrease_identity_verified==1);
mathdisplay(translated.value(1));

% This finite search leaves stability unresolved when its square template cannot be used.
record unresolved=sympoly("search_diagonal_lyapunov",-x+x^2,x,options(weights=1,equilibrium=0,lower=lower,upper=upper,level="1/8",positive_margin=1,decrease_margin="3/2"));
assert(unresolved.outcome=="search_exhausted" && unresolved.selected_candidate==0 && unresolved.candidates_tested==1);
display(unresolved.search_log);
