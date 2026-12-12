% Exported Pentarnion Studio worksheet.

% Worksheet cell symbols
use_algebra("A_gamma", gamma=1);
syms t s x y z w real;
pentarnion p = s + x*i + y*j + z*k + w*ell;

% Worksheet cell six-words
A = p;
% Exact coordinates of B = i + ell and C = j in the basis (1, i, j, k, ell).
symbolic_element B = symfromcomponents([0;1;0;0;1]);
symbolic_element C = symfromcomponents([0;0;1;0;0]);
word1 = (C*A)*B;
word2 = C*(A*B);
word3 = (A*C)*B;
word4 = A*(C*B);
word5 = (A*B)*C;
word6 = A*(B*C);
weighted_words = expand(symcomponents(word1-word2+2*(word3-word4)-3*(word5-word6)));
weighted_words

% Worksheet cell square-flow
square_model = symode(p*p, [s;x;y;z;w], t);
square_model

% Worksheet cell coefficient-radius
spherical_chart = symcoords(square_model, "hyperspherical5", options(radius="coefficient"));
spherical_model = symtransform(square_model, spherical_chart);
spherical_model

% Worksheet cell split-polar
split_chart = symcoords(square_model, "splitpolar5");
split_model = symtransform(square_model, split_chart);
split_model

% Worksheet cell metric-radius
% The nonorthogonal Gram matrix defines radius in the original coefficient basis.
scaling_model = symode(2*p, [s;x;y;z;w], t);
symbolic_matrix gram = symexact([2,1,0,0,0;1,2,0,0,0;0,0,1,0,0;0,0,0,3,1;0,0,0,1,2]);
metric_chart = symcoords(scaling_model, "hyperspherical5", options(radius="metric", gram=gram));
metric_model = symtransform(scaling_model, metric_chart);
metric_model

% Worksheet cell simulate-and-plot
display("Exact square at a numerical input",
    symnumeric(p*p, options(s=0.15, x=0.2, y=-0.1, z=0.05, w=0.08)));
record solution_square = symsolve(square_model, [0.15;0.2;-0.1;0.05;0.08],
    options(t0=0, t1=0.5, sample_step=0.01, method="bdf"));
assert(abs(solution_square.values(1,1)-0.15)<1e-12);
figure(1, "Name", "Square flow in Pentarnion coordinates");
subplot(1,2,1);
plot(solution_square.t, solution_square.values(:,1));
title("Scalar component");
xlabel("Time");
ylabel("s");
subplot(1,2,2);
plot3(solution_square.values(:,2), solution_square.values(:,3), solution_square.values(:,4));
title("Projection onto i, j, k");
xlabel("i");
ylabel("j");
zlabel("k");
