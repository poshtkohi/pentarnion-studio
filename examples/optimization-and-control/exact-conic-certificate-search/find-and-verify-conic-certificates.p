syms x y real;
symbolic_matrix pencil=[x,1;1,y];
record feasible=sympoly("search_affine_sdp",pencil,[x;y]);
assert(feasible.outcome=="verified_feasible" && feasible.certificate_rank>=1);
display(feasible.primal_point);
mathdisplay(feasible.value);

symbolic_matrix impossible=[x,1;1,-1-x];
record separated=sympoly("search_affine_sdp",impossible,[x]);
assert(separated.outcome=="verified_infeasible" && separated.certificate_rank>=1);
mathdisplay(separated.value);

symbolic polynomial=1+x^2+y^2+x^4+x^2*y^2+y^4;
record squares=sympoly("search_sos",polynomial,[x;y]);
assert(squares.outcome=="verified_sos" && squares.certificate_rank>=3);
display(squares.gram_basis);
mathdisplay(squares.value);
