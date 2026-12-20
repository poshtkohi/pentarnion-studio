use_algebra("A_gamma",gamma=1);
% Real filter weights act on the ordered coordinates of the signal.
pentarnionmatrix p=[i,j,ell,1];
pentarnionmatrix filtered=filter([0.5,0.5],[1],p);
assert(norm2(filtered(3)-(0.5*j+0.5*ell))<1e-24);

% Fourier real/imaginary parts each retain all Pentarnion coefficients.
% The Fourier imaginary unit is external to the algebra's basis.
record spectrum=fft(p);
record reconstruction=ifft(spectrum);
assert(norm2(reconstruction.real(2)-j)<1e-24);
assert(norm2(reconstruction.imag(3))<1e-24);

record waves=wavedec(p,2,"haar");
pentarnionmatrix restored=waverec(waves);
assert(norm2(restored(3)-ell)<1e-24);

% A nonunital Lie algebra needs no multiplication or unit for Fourier analysis.
algebra L=builtin_algebra("lie_so3");
record F=fft([L.x,L.y]);
assert(algebra_norm(F.real(1)-(L.x+L.y))<1e-12);
record inverse=ifft(F);
assert(algebra_norm(inverse.real(2)-L.y)<1e-12);
display("Filtered Pentarnion",filtered(3),"Recovered Lie-algebra sample",inverse.real(2));

% A user-defined multiplication table retains its own ordered basis.
algebra Dual=import_algebra("dual-numbers.json");
record D=fft([Dual.eps,2*Dual.eps,3*Dual.eps,4*Dual.eps]);
record R=ifft(D);
assert(algebra_norm(R.real(3)-3*Dual.eps)<1e-12);
record V=wavedec([Dual.eps,2*Dual.eps,3*Dual.eps,4*Dual.eps],1,"haar");
record Z=filterstate([0.5,0.5],1,[Dual.eps,2*Dual.eps]);
record Q=filterstate([0.5,0.5],1,[3*Dual.eps,4*Dual.eps],options(initial_state=Z.final_state));
assert(algebra_norm(Q.values(1)-2.5*Dual.eps)<1e-12);
matrix<Dual,1,4> reconstructed=waverec(V);
assert(algebra_norm(reconstructed(4)-4*Dual.eps)<1e-12);
display("Imported dual-number signal recovered",R.real(3),reconstructed(4));
