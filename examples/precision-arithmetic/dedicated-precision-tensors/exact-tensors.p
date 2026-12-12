% Column-major exact tensors
bigint large = bigint("2^100") + 1;
tensor<bigint,2,2> exact_cells = tensor(large, [2,2]);
bigint peeled = exact_cells(2,1) - bigint("2^100");
assert(peeled == 1);
exact_cells(:,2) = 3;
assert(exact_cells(2,2) == 3 && exact_cells(1,1) == large);
tensor<bigint,2,2> incremented = exact_cells + 1;
assert(incremented(2,2) == 4);
tensor<bigint,2,1> second_column = incremented(:,2);
assert(sum(second_column) == 8 && mean(second_column) == rational(4));

tensor<rational,2,2> fractions = tensor((rational(1,7),rational(2,7),rational(3,7),rational(4,7)), [2,2], "rational");
assert(fractions(1,2) == rational(3,7) && fractions(2,1) == rational(2,7));
tensor<rational,4> flat = tensor(fractions,[4]);
assert(flat(3) == rational(3,7));
tensor<rational,2,2> squares=fractions.*fractions;
assert(squares(2,2) == rational(16,49));
mathdisplay(mean(fractions));
