% A repeated right operand makes the bracket parameter unidentifiable in H and O.
function mltensor bracket_field(mltensor x,mltensor a,mltensor theta) {
    mltensor left=mlalgmul(mlalgmul(a,x),x);
    mltensor right=mlalgmul(a,mlalgmul(x,x));
    return right+mlscale(theta,left-right);
}

function mltensor probe(mltensor theta,mltensor a,mltensor x,mltensor probe_weights) {
    return mlsum(mlmul(mlcoords(bracket_field(x,a,theta)),probe_weights));
}

string study_device="cpu";
string study_dtype="float64";
real exact_tol=1e-12;
if (study_dtype=="float32") { exact_tol=2e-6; }

algebra H=builtin_algebra("quaternion");
element<H> h_a=1-2*H.i+H.k;
tensor<H,3> h_samples=tensor(H.j,[3]);
h_samples(2)=2+H.i-2*H.j+H.k;
h_samples(3)=-H.i+3*H.j-2*H.k;
algebra O=builtin_algebra("octonion");
element<O> o_a=1-O.e2+2*O.e5+O.e6;
tensor<O,3> o_samples=tensor(O.e3,[3]);
o_samples(2)=1+O.e1-2*O.e3+O.e7;
o_samples(3)=2*O.e2+O.e3+O.e4-3*O.e6;
for (sample=1:3) {
    element<H> h=h_samples(sample);
    element<O> o=o_samples(sample);
    assert((h_a*h)*h==h_a*(h*h));
    assert((o_a*o)*o==o_a*(o*o));
}
mltensor h_a_ml=mltensor(h_a,options(device=study_device,dtype="float64"));
mltensor h_x=mltensor(h_samples,options(device=study_device,dtype="float64"));
mltensor o_a_ml=mltensor(o_a,options(device=study_device,dtype="float64"));
mltensor o_x=mltensor(o_samples,options(device=study_device,dtype="float64"));
mltensor theta=mltensor(0.35,options(device=study_device,dtype="float64"));
mltensor hg=mltensor([1,-2,3,-4;5,6,-7,8;3,2,1,4],options(device=study_device,dtype="float64"));
mltensor og=mltensor([1,-2,3,4,5,6,7,-8;8,7,-6,5,4,3,2,1;1,5,3,-2,4,8,-5,2],options(device=study_device,dtype="float64"));
assert(mlhost(coordinate_mse(mlalgmul(mlalgmul(h_a_ml,h_x),h_x),mlalgmul(h_a_ml,mlalgmul(h_x,h_x))),"scalar")<exact_tol);
assert(mlhost(coordinate_mse(mlalgmul(mlalgmul(o_a_ml,o_x),o_x),mlalgmul(o_a_ml,mlalgmul(o_x,o_x))),"scalar")<exact_tol);
record h_result=mlvaluegrad(@probe,options(theta=theta),options(a=h_a_ml,x=h_x,probe_weights=hg));
record o_result=mlvaluegrad(@probe,options(theta=theta),options(a=o_a_ml,x=o_x,probe_weights=og));
real h_gradient=mlhost(h_result.gradients.theta,"scalar");
real o_gradient=mlhost(o_result.gradients.theta,"scalar");
assert(h_result.used.theta==1 && abs(h_gradient)<exact_tol);
assert(o_result.used.theta==1 && abs(o_gradient)<exact_tol);
display(h_gradient);
display(o_gradient);
