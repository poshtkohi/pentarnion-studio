algebra H=builtin_algebra("quaternion");
record planes=symstructure("coordinate_spaces",H,options(dimension=2,kind="subalgebra"));
assert(planes.candidate_count==6 && planes.space_count==3 && planes.excluded_count==3);
assert(symnumeric(planes.value(1,1))==1 && symnumeric(planes.value(1,3))==1);
assert(symnumeric(planes.value(2,1))==1 && symnumeric(planes.value(4,3))==1);
display(planes.text);
mathdisplay(planes.value);

% The three closed planes are not ideals under products with the whole algebra.
record ideal_planes=symstructure("coordinate_spaces",H,options(dimension=2,kind="two_sided_ideal"));
assert(ideal_planes.space_count==0 && ideal_planes.excluded_count==6);
display(ideal_planes.text);

% In the dual numbers the nilpotent basis line is an ideal.
algebra D=builtin_algebra("dual");
record nil_line=symstructure("coordinate_spaces",D,options(dimension=1,kind="two_sided_ideal"));
assert(nil_line.space_count==1 && nil_line.excluded_count==1);
assert(symnumeric(nil_line.value(1,1))==0 && symnumeric(nil_line.value(2,1))==1);
mathdisplay(nil_line.value);
