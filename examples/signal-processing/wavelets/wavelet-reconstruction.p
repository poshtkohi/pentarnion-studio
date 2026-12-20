% Haar (db1) analysis uses orthogonal averages and differences.
matrix x=[1,2,3,4,5,6,7,8];
record H=dwt(x,"haar");
matrix h=idwt(H);
assert(norm(h-x,"fro")<1e-12);

% The record stores the packed bands and their sizes needed by the inverse.
% Odd sample counts are supported with periodic or zero boundary extension.
matrix odd=[1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17];
record W=wavedec(odd,2,"db2",options(boundary="periodic"));
matrix recovered=waverec(W);
assert(norm(recovered-odd,"fro")<1e-10);

matrix smooth=sin((0:63)/10);
record D=wavedec(smooth,2,"db4",options(boundary="zero"));
matrix restored=waverec(D);
assert(norm(restored-smooth,"fro")<1e-10);
display("Band lengths",W.lengths,"Daubechies reconstruction error",norm(restored-smooth));
