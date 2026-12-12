use_algebra("A_gamma", gamma=1);
clc;
clear;

% Interpret p'=p*p in the fixed order (1, i, j, k, ell).
syms t s x y z w real;
pentarnion p = s + x*i + y*j + z*k + w*ell;
square_model = symode(p*p, [s;x;y;z;w], t);
square_model

% The two systems below are full coordinate rewrites. The printed domain
% conditions apply even if a derivative simplifies to zero on the boundary.
spherical_chart = symcoords(square_model, "hyperspherical5", options(radius="coefficient"));
spherical_model = symtransform(square_model, spherical_chart);
spherical_model

split_chart = symcoords(square_model, "splitpolar5");
split_model = symtransform(square_model, split_chart);
split_model

% A separate scaling test illustrates metric radius with a nonorthogonal Gram
% matrix in the original coefficient order. It keeps the same algebra basis.
scaling_model = symode(2*p, [s;x;y;z;w], t);
symbolic_matrix gram = symexact([2,1,0,0,0; 1,2,0,0,0; 0,0,1,0,0; 0,0,0,3,1; 0,0,0,1,2]);
metric_chart = symcoords(scaling_model, "hyperspherical5", options(radius="metric", gram=gram));
metric_model = symtransform(scaling_model, metric_chart);
metric_model
