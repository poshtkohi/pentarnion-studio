% Certify biorthogonal left and right eigenvectors for a nonnormal complex matrix.
use_algebra("A_gamma",gamma=1);
symbolic_matrix real_part=symexactmatrix("[1,4;0,2]");
symbolic_matrix imag_part=symexactmatrix("[3,-1;0,-2]");
record spectral=symadvanced("complex_spectrum",real_part,options(imaginary=imag_part,bits=160,vectors=1));
assert(spectral.outcome=="enclosed_distinct" && spectral.evidence=="interval_certified");
assert(spectral.has_eigenvectors==1 && spectral.eigenvector_status=="certified");
symbolic_matrix left_bounds=spectral.left_eigenvectors;
symbolic_matrix right_bounds=spectral.right_eigenvectors;

% The two bound matrices list L and R entries in row-major order.
% For the eigenvalue in row k of value, row k of L and column k of R are paired.
assert(symtruth(sympredicate("ge",left_bounds(4,2)-left_bounds(4,1)))=="true");
assert(symtruth(sympredicate("ge",right_bounds(4,4)-right_bounds(4,3)))=="true");
mathdisplay(spectral.value);
mathdisplay(left_bounds);
mathdisplay(right_bounds);

% A repeated eigenvalue is certified as a cluster without individual vectors.
record repeated=symadvanced("complex_spectrum",symexactmatrix("[2,0;0,2]"),options(bits=64,max_bits=64,vectors=1));
assert(repeated.outcome=="enclosed_clusters" && repeated.has_value==1);
assert(repeated.has_eigenvectors==0 && repeated.eigenvector_status=="unavailable");
mathdisplay(repeated.value);
