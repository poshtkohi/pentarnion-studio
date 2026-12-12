% Both coordinates stay in multiprecision until an explicit evalf conversion.
symbolic precise=vpa("1.1234567890123456789012345678901234567+1e-75*I",150);
mathdisplay(precise);

% This subtraction resolves a term that binary64 would discard.
symbolic residue=vpa("realpart((1+1e-75*I)*(1-1e-75*I))-1",200);
complex observed_residue=evalf(residue);
assert(abs(realpart(observed_residue)/1e-150-1)<1e-15);
mathdisplay(residue);

syms z complex;
symbolic squared=vpa(z*z,150,options(z=precise));
mathdisplay(squared);
complex principal_root=evalf(vpa("sqrt(-4)+0*I",100));
assert(realpart(principal_root)==0 && imagpart(principal_root)==2);
