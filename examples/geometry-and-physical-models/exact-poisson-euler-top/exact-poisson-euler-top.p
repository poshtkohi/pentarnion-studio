% The Lie-Poisson tensor for the Euler top, with X_H = P*grad(H).
syms x y z real;
symbolic_matrix P = [0,z,-y;-z,0,x;y,-x,0];
symbolic H = (x^2+2*y^2+3*z^2)/2;
symbolic_matrix F = [-y*z;2*z*x;-x*y];
record top = sympoly("poisson_structure",P,[x;y;z],
    options(hamiltonian=H,dynamics=F,casimirs=x^2+y^2+z^2));
assert(top.poisson_status=="verified" && top.hamiltonian_status=="matched" &&
    top.casimir_status=="verified");
mathdisplay(top.hamiltonian_field);

% Recover a quadratic Hamiltonian and the nonconstant Casimir basis.
record recovered = sympoly("poisson_structure",P,[x;y;z],options(dynamics=F,degree=2));
assert(recovered.hamiltonian_status=="matched" && recovered.casimir_dimension==1);
mathdisplay(recovered.hamiltonian);
mathdisplay(recovered.casimir_basis);
