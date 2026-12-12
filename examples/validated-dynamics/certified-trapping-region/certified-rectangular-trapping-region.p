% A coupled rational field on [-1,1] by [0,1].
syms x y real;
symbolic_matrix lower=symexact([-1;0]);
symbolic_matrix upper=symexact([1;1]);
symbolic_matrix field=[-x*(y^2-y+symexact("1/3"));symexact("1/2")-y+x/8];
record proof=sympoly("certify_trapping_region",field,[x;y],options(lower=lower,upper=upper));
assert(proof.outcome=="strictly_inward" && proof.evidence=="interval_certified");
assert(proof.certified_faces==4 && proof.visited_cells>5);
display(proof.text);
display(proof.face_report);

% A positive x rate on the upper face disproves forward invariance.
record escape=sympoly("certify_trapping_region",[x;-y],[x;y],
    options(lower=symexact([-1;-1]),upper=symexact([1;1])));
assert(escape.outcome=="outward_witness" && escape.outward_faces==2);

% Cancellation in the input must preserve the original pole y=0.
symbolic cancelled=(y/y)*(-x);
record pole=sympoly("certify_trapping_region",[cancelled;-y],[x;y],
    options(lower=symexact([-1;-1]),upper=symexact([1;1]),max_cells=32));
assert(pole.outcome=="domain_unresolved");
