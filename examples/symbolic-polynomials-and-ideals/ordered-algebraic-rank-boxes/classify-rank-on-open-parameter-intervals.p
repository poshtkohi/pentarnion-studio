syms a x y real;
symbolic_matrix f=symexactmatrix("[-2;0;1]");
record charts=sympoly("algebraic_system_cases",[x^2-a,0;0,y^2-3],a,
    options(modulus=f,lower=1,upper=rational(3,2),parameters=[x;y],parameter_intervals=[1,a;1,2]));
assert(charts.generic_rank==2 && charts.case_count==4 && charts.unresolved_feasibility_count==0);
record boundary=sympoly("algebraic_system_cases",x-a,a,
    options(modulus=f,lower=1,upper=rational(3,2),parameters=x,parameter_intervals=[1,a]));
assert(boundary.case_count==1 && boundary.generic_rank==1);
record excluded=sympoly("algebraic_system_cases",x-a,a,
    options(modulus=f,lower=1,upper=rational(3,2),parameters=x,parameter_intervals=[1,a],point=a));
assert(excluded.domain_status=="excluded");
mathdisplay(charts);
