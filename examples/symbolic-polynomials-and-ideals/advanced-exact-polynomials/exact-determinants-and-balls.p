% Optional FLINT determinant and certified Arb enclosure.

record determinant = symadvanced("flint_determinant",symexact([1/2,1/3;1/7,1/5]));
assert(determinant.execution == "completed" || determinant.execution == "unavailable_provider");
if (determinant.execution == "completed") {
    assert(abs(symnumeric(determinant.value)-11/210) < 1e-14);
}
mathdisplay(determinant);

record enclosure = symadvanced("flint_sqrt_ball",2,options(bits=128));
assert(enclosure.execution == "completed" || enclosure.execution == "unavailable_provider");
if (enclosure.execution == "completed") {
    assert(enclosure.representation == "rigorous_enclosure");
}
mathdisplay(enclosure);
