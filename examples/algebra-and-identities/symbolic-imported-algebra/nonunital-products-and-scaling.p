clc;
clear;

algebra TA6 = import_algebra("ta6-nonunital.json");
symbolic_element e0 = symexact(TA6.e0);
symbolic_element e1 = symexact(TA6.e1);

% The checked syntax keeps both parenthesisations and their ordered products.
symbolic_element left_product = simplify((e0*e0)*e0);
symbolic_element right_product = simplify(e0*(e0*e0));
left_product
right_product

% Check exact output and independently evaluate the numerical basis products.
assert(symtext(left_product)==symtext(e0));
assert(symtext(right_product)==symtext(0*e0));
assert(symlatex(left_product)!=symlatex(right_product));
assert(symnumeric(left_product)==(TA6.e0*TA6.e0)*TA6.e0);
assert(symnumeric(right_product)==TA6.e0*(TA6.e0*TA6.e0));
assert(symnumeric(left_product)==TA6.e0);
assert(symnumeric(right_product)==0*TA6.e0);
matrix ordered_components = symnumeric(symcomponents(left_product-right_product));
assert(ordered_components(1)==1 && ordered_components(2)==0);

% Left and right scalar multiplication are well-defined without a unit.
symbolic scale = symexact("3/2");
symbolic_element combination = e0+2*e1;
symbolic_element scaled_left = scale*combination;
symbolic_element scaled_right = combination*scale;
assert(symtext(scaled_left)==symtext(scaled_right));
assert(symnumeric(scaled_left)==1.5*TA6.e0+3*TA6.e1);
assert(symnumeric(scaled_right)==1.5*TA6.e0+3*TA6.e1);

% For a general p, (p*e0)*e0=p and p*(e0*e0)=0. Generate the scalar
% equations through the checked numerical lowering path.
syms t x y real;
element<TA6> p = x*e0+y*e1;
symbolic_model left_flow = symode((p*e0)*e0, [x;y], t);
symbolic_model right_flow = symode(p*(e0*e0), [x;y], t);
left_flow
right_flow
string left_source = symcode(left_flow, "fixture_rhs");
string right_source = symcode(right_flow, "fixture_rhs");
assert(left_source!=right_source);

% Round-trip the products and their imported multiplication table in the
% built-in workspace format. Change the values first to check replacement.
save("ta6-symbolics-roundtrip.pws","left_product","right_product");
left_product = 0*e0;
right_product = e0;
load("ta6-symbolics-roundtrip.pws","left_product","right_product");
assert(symtext(left_product)==symtext(e0));
assert(symtext(right_product)==symtext(0*e0));
assert(symnumeric(left_product-right_product)==TA6.e0);
display("TA6 exact products, scalar scaling, lowering and workspace round trip passed.");
