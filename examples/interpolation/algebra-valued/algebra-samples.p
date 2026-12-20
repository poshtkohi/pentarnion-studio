use_algebra("A_gamma",gamma=1);
% Coordinates of a Pentarnion-valued field are interpolated in its basis.
% No products between distinct samples and no scalar extraction are needed.
pentarnionmatrix samples=[i,j];
pentarnion p=interp1([0,1],samples,0.25);
assert(norm2(p-(0.75*i+0.25*j))<1e-24);
pentarnionmatrix segment=interp1([0,1],samples,[0.25,0.75]);
assert(norm2(segment(2)-(0.25*i+0.75*j))<1e-24);

% An explicitly algebra-valued field can use a nonunital Lie algebra.
% Interpolation uses real coordinate combinations, which are well-defined
% even though this multiplication is not associative and has no unit.
algebra L=builtin_algebra("lie_so3");
element<L> midpoint=interp1([0,1],[L.x,L.y],0.5);
assert(algebra_norm(midpoint-(0.5*L.x+0.5*L.y))<1e-12);
element<L> surface=interp2([0,1],[0,1],[L.x,L.x+L.z;L.y,L.y+L.z],0.25,0.75);
assert(algebra_norm(surface-(0.25*L.x+0.75*L.y+0.25*L.z))<1e-12);

% Imported multiplication tables have the same coordinatewise semantics.
algebra Custom=import_algebra("dual-numbers.json");
element<Custom> q=interp1([0,1,2],[Custom.eps,2*Custom.eps,3*Custom.eps],0.75,"pchip");
assert(algebra_norm(q-1.75*Custom.eps)<1e-12);
display("Pentarnion, Lie algebra and user-defined algebra samples",p,midpoint,surface,q);

% Octonions and Clifford multivectors also retain their full basis.
algebra O=builtin_algebra("octonion");
element<O> oct=interp1([0,1,2],[O.e1,O.e1+O.e4,O.e1+2*O.e4],0.25,"akima");
assert(algebra_norm(oct-(O.e1+0.25*O.e4))<1e-12);

% Barycentric interpolation combines three Clifford vector observations.
algebra Cl=builtin_algebra("clifford",options(p=3,q=0));
matrix<Cl,1,1> field=scatteredinterp([0,0;1,0;0,1],[Cl.e1;Cl.e2;Cl.e3],[0.25,0.25],"linear");
assert(algebra_norm(field(1)-(0.5*Cl.e1+0.25*Cl.e2+0.25*Cl.e3))<1e-12);
display("Octonion and Clifford samples",oct,field(1));
