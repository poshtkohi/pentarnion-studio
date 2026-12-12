% Both matrices store real and imaginary coordinates at 180 working digits.
symbolic_matrix a=vpa(symexactmatrix("[1+1e-70*I, I]","complex"),180);
symbolic_matrix b=vpa(symexactmatrix("[1-1e-70*I;0]","complex"),180);
symbolic_matrix product=vpa(a*b,180);

% The real residual is of order 10^-140. Input or output conversion to
% binary64 before the multiplication would erase it.
symbolic real_difference=vpa(realpart(product(1,1))-1,180);
complex observed=evalf(real_difference);
assert(abs(realpart(observed)/1e-140-1)<1e-14);
assert(imagpart(observed)==0);
mathdisplay(real_difference);

% Matrix indices keep the declared complex scalar domain.
complex second=evalf(a(1,2));
assert(realpart(second)==0 && imagpart(second)==1);
mathdisplay(a);
