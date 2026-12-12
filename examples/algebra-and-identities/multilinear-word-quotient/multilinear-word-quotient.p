record all_words=symadvanced("multilinear_words",3);
assert(all_words.word_count==12 && all_words.quotient_dimension==12);
assert(all_words.has_projection==0);
display(all_words.word_labels);

% In the fixed order the two words are ((x1*x2)*x3) and (x1*(x2*x3)).
% Their difference is the supplied associativity relation. Its double is redundant.
symbolic_matrix relations=symexactmatrix("[1,-1;2,-2]");
record factored_words=symadvanced("multilinear_words",3,
    options(permutations="fixed",identities=relations));
assert(factored_words.identity_count==2 && factored_words.identity_rank==1);
assert(factored_words.quotient_dimension==1 && factored_words.has_projection==1);
assert(symnumeric(factored_words.value(1))==2);
assert(symzero(factored_words.projection(1,1)-1)=="proved");
assert(symzero(factored_words.projection(1,2)-1)=="proved");
display(factored_words.word_labels);
mathdisplay(factored_words.projection);

% Multilinear degree five has 120 permutations and 14 binary bracketings each.
record largest=symadvanced("multilinear_words",5);
assert(largest.word_count==1680 && largest.quotient_dimension==1680);
