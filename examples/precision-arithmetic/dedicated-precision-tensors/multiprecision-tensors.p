% Precision per tensor cell
mpreal origin = mpreal("1e90",135);
tensor<mpreal,2> anchors = tensor(origin, [2]);
tensor<mpreal,2> perturbed = anchors + 1;
tensor<mpreal,2> offsets = perturbed - anchors;
assert(sum(offsets) == 2 && offsets(2) == 1);

mpcomplex seed = mpcomplex("2+1e-90*I",145);
tensor<mpcomplex,2> complex_cells = tensor(seed,[2]);
complex_cells(2) = mpcomplex("1",150);
assert(imagpart(sum(complex_cells)) > 0);
assert(realpart(sum(complex_cells)) == 3);
assert(complex_cells(2) == mpcomplex("1",50));
mathdisplay(sum(complex_cells));
