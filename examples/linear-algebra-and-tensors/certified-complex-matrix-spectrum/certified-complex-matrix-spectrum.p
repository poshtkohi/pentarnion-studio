% Certify the spectrum of a nonsymmetric matrix with imaginary entries.
use_algebra("A_gamma",gamma=1);
symbolic_matrix real_part=symexactmatrix("[1,4;0,2]");
symbolic_matrix imag_part=symexactmatrix("[3,-1;0,-2]");
record spectrum=symadvanced("complex_spectrum",real_part,options(imaginary=imag_part,bits=160));
assert(spectrum.outcome=="enclosed_distinct");
assert(spectrum.evidence=="interval_certified" && spectrum.cluster_count==2);
assert(evalf(spectrum.value(1,5)+spectrum.value(2,5))==2);
mathdisplay(spectrum.value);

% The repeated eigenvalue is represented by one rectangle with count two.
record repeated=symadvanced("complex_spectrum",symexactmatrix("[2,0;0,2]"),options(bits=64,max_bits=64));
assert(repeated.outcome=="enclosed_clusters");
assert(repeated.cluster_count==1 && evalf(repeated.value(1,5))==2);
mathdisplay(repeated.value);
