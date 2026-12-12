syms x y real;
symbolic_matrix selected=symfrechet(x^10*y^6,[x;y],options(order=16,indices=[10,6;9,7]));
assert(symzero(selected(1,1)-2612736000)=="proved");
assert(symzero(selected(1,2))=="proved");
symbolic_matrix unit=symexactmatrix("[1;0]");
symbolic held=symfrechet(x^16,[x;y],[x;0],
    unit,unit,unit,unit,unit,unit,unit,unit,unit,unit,unit,unit,unit,unit,unit);
assert(symzero(held-20922789888000*x)=="proved");
mathdisplay(selected);
mathdisplay(held);

% Request one mixed partial of order 64 and a compact 32-direction contraction.
symbolic_matrix mixed64=symfrechet(x^40*y^24,[x;y],options(order=64,indices=[40,24;39,25]));
assert(symzero(mixed64(1,1)-symexact("506233333440881500740201428218680246206901291021586315345920000000000000"))=="proved");
assert(symzero(mixed64(1,2))=="proved");
symbolic_matrix directions32=symexactmatrix("[1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1;1]");
symbolic contraction32=symfrechet(x^32,x,options(directions=directions32));
assert(symzero(contraction32-symexact("263130836933693530167218012160000000"))=="proved");
mathdisplay(mixed64);
