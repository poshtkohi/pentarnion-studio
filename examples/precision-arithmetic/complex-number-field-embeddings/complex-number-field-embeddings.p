% Select the two nonreal embeddings of Q[a]/(a^2+1).
syms a real;
symbolic_matrix coefficients=symexactmatrix("[1;0;1]");
symbolic_matrix above=symexactmatrix("[-1/4,1/4;3/4,5/4]");
symbolic_matrix below=symexactmatrix("[-1/4,1/4;-5/4,-3/4]");
record positive=sympoly("algebraic_field",1/a,a,options(modulus=coefficients,complex_box=above));
record negative=sympoly("algebraic_field",1/a,a,options(modulus=coefficients,complex_box=below));
assert(positive.generator_embedding=="isolated_complex" && negative.generator_embedding=="isolated_complex");
assert(positive.complex_root_index==1 && negative.complex_root_index==2);
assert(symtext(positive.value)==symtext(negative.value));
assert(evalf(positive.value(1,1))==0 && evalf(positive.value(1,2))==-1);
mathdisplay(positive.value);
display("Selected root indices: ",positive.complex_root_index,", ",negative.complex_root_index);
