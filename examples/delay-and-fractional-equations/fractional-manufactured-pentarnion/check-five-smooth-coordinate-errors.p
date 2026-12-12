use_algebra("A_gamma", gamma=1);

% The five manufactured exponents are 3, 4, 5, 6 and 7.
% The exact forcing uses D^(1/2)(t^n)=Gamma(n+1)/Gamma(n+1/2)*t^(n-1/2).
native function pentarnion coupled_source(real t, pentarnion p) {
    real t2=t*t;
    real t3=t2*t;
    real t4=t3*t;
    real t5=t4*t;
    real t6=t5*t;
    real t7=t6*t;
    real g3=16.0/(5.0*sqrt(3.14159265358979323846));
    real g4=g3*8.0/7.0;
    real g5=g4*10.0/9.0;
    real g6=g5*12.0/11.0;
    real g7=g6*14.0/13.0;
    pentarnion p_star=0.125+0.5*t3+(-0.2+0.9*t4)*i+(0.3-0.5*t5)*j
        +(0.05+1.2*t6)*k+(-0.07+1.1*t7)*ell;
    pentarnion force=sqrt(t)*(0.5*g3*t2+(0.9*g4*t3)*i-(0.5*g5*t4)*j
        +(1.2*g6*t5)*k+(1.1*g7*t6)*ell);
    return force+0.02*(((i*p)*p)-i*(p*p)-((i*p_star)*p_star)+i*(p_star*p_star));
}
pentarnion p_initial=0.125-0.2*i+0.3*j+0.05*k-0.07*ell;
record coarse=fdesolve(@coupled_source,p_initial,options(alpha="1/2",t0=0,t1=1,
    steps=64,method="pi_trapezoid"));
record fine=fdesolve(@coupled_source,p_initial,options(alpha="1/2",t0=0,t1=1,
    steps=128,method="pi_trapezoid"));
assert(coarse.completed==1 && fine.completed==1);
matrix reference_final=[0.625,0.7,-0.2,1.25,1.03];
matrix coarse_error=coarse.values(end,:)-reference_final;
matrix fine_error=fine.values(end,:)-reference_final;
assert(norm(fine_error)<0.001);
assert(norm(fine_error)<0.4*norm(coarse_error));
display("Coarse and fine terminal errors in the five ordered basis coordinates");
display(coarse_error,fine_error);

matrix clock=fine.t;
matrix exact_scalar=0.125+0.5*clock.^3;
figure(1);
subplot(2,1,1);
plot(clock,fine.values(:,1));hold("on");plot(clock,exact_scalar);hold("off");
title("Scalar coordinate and manufactured reference");
subplot(2,1,2);
plot(fine.values(:,2),fine.values(:,3));
title("Phase projection onto the i and j coordinates");
