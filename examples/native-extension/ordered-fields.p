use_algebra("A_gamma", gamma=0.6);

import extension "./ordered-fields.pnx.json" as fields;

% F_eta(p) = A*p + (1-eta)*B*(p*p) + eta*(B*p)*p with explicit grouping.
pentarnion A = -0.5 + 0.2*i;
pentarnion B = 0.2 + 0.8*j - 0.1*ell;
pentarnion p = 0.4 + i - 0.3*j + 0.2*ell;
pentarnion h = 0.1 - 0.2*i + 0.3*j - 0.4*k + 0.1*ell;
real eta = 0.75;

function pentarnion field_reference(pentarnion state, pentarnion left, pentarnion right, real mix) {
    return left*state + (1-mix)*(right*(state*state)) + mix*((right*state)*state);
}

pentarnion fp = fields.rhs(p, A, B, eta);
assert(norm2(fp-field_reference(p,A,B,eta)) < 1e-24);
pentarnion difference = fields.rhs(p,A,B,0.0)-fields.rhs(p,A,B,1.0);
assert(norm2(difference) > 1e-6);

% Validate the analytic Jacobian against a centered directional derivative.
matrix J = fields.jacobian(p,A,B,eta);
real step_size = 1e-6;
pentarnion d = (field_reference(p+step_size*h,A,B,eta)-field_reference(p-step_size*h,A,B,eta))/(2*step_size);
matrix direction = [coeff(h,0);coeff(h,1);coeff(h,2);coeff(h,3);coeff(h,4)];
matrix derivative = [coeff(d,0);coeff(d,1);coeff(d,2);coeff(d,3);coeff(d,4)];
real jacobian_error = norm(J*direction-derivative);
assert(jacobian_error < 1e-8);

% A two-result call returns a typed record and shares one worker launch.
record fused = fields.value_and_jacobian(p,A,B,eta);
assert(norm2(fused.value-fp) < 1e-24);
assert(norm(fused.jacobian*direction-J*direction) < 1e-12);

% One extension call handles the entire two-by-two batch.
pentarnionmatrix states = [p,p+h; p-h,p+2*h];
pentarnionmatrix values = fields.batch(states,A,B,eta);
for (row = 1:2) {
    for (column = 1:2) {
        pentarnion fref = field_reference(states(row,column),A,B,eta);
        assert(norm2(values(row,column)-fref) < 1e-24);
    }
}

display("RHS, Jacobian and column-major batch verified.");
display("Jacobian directional error", jacobian_error);
record extension_package = fields.info();
assert(extension_package.package_id == "org.pentarnion.examples.ordered_fields");
assert(extension_package.export_count == 4);
assert(extension_package.binary_sha256 != "");
assert(extension_package.roles.rhs == "ode_rhs");
display("Extension binary SHA-256", extension_package.binary_sha256);
