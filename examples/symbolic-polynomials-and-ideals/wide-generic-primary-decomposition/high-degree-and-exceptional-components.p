syms x y t u v w real;
symbolic s=t^2+u^2+v^2+w^2;

% Two degree-17 covers over four independent variables.
record high=sympoly("ideal_decompose",(x^17+s)*(x^17+s+1),[x;t;u;v;w],options(generic_first=1,max_trials=6));
assert(high.complete==1 && high.component_count==2 && high.generic_dimension==34);
assert(high.generic_certificate=="primitive_principal_fibre");
mathdisplay(high.radical_components);

% A finite quotient in two dependent variables over four independent ones.
record multi=sympoly("ideal_decompose",[x^2-s-1;y^2-s-1],[x;y;t;u;v;w],options(generic_first=1,max_trials=6));
assert(multi.complete==1 && multi.generic_dimension==4 && multi.component_count==2);
mathdisplay(multi.value);

% The second component is embedded on t=0 and retains multiplicity.
symbolic f=x^2+s;
record exceptional=sympoly("ideal_decompose",[t^2*f;f^2],[x;t;u;v;w],options(generic_first=1,max_trials=6));
assert(exceptional.complete==1 && exceptional.component_count==2);
assert(exceptional.generic_certificate=="primitive_principal_fibre");
mathdisplay(exceptional.value);
mathdisplay(exceptional.radical_components);
