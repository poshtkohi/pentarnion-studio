syms x t real;
symbolic_model manufactured=symode(3+2*(t-7/5),x,t);
record at50=mpfdesolve(manufactured,"5/7",[7/5;12/5],
    options(alpha="1/2",steps=7,digits=50,method="pece"));
record at100=mpfdesolve(manufactured,"5/7",[7/5;12/5],
    options(alpha="1/2",steps=7,digits=100,method="pi_trapezoid"));
symbolic exact_final=vpa("5/7+26/(3*sqrt(pi))",115);
real error50=evalf(abs(vpa(at50.values(2,1)-exact_final,110)));
real error100=evalf(abs(vpa(at100.values(2,1)-exact_final,110)));
assert(at50.completed && at100.completed && error50<1e-45 && error100<1e-95);
display("Analytic forcing errors at 50 and 100 working digits",error50,error100);

symbolic_model relax=symode(-x,x,t);
record first=mpfdesolve(relax,1,[0;1/2],options(alpha="1/2",steps=16,
    digits=80,method="pi_trapezoid",retain_checkpoint=1));
record archive=analysisrecord("MPFR Caputo continuation",options(history=first.checkpoint));
saveanalysis("mpfr-caputo-history.penta-analysis",archive);
record restored=loadanalysis("mpfr-caputo-history.penta-analysis",archive);
record next=mpfderesume(relax,restored.data.history,options(additional_steps=16));
record uninterrupted=mpfdesolve(relax,1,[0;1/2;1],options(alpha="1/2",steps=32,
    digits=80,method="pi_trapezoid",refinement=1));
assert(next.completed && next.accepted_steps==32);
assert(evalf(abs(vpa(next.values(17,1)-uninterrupted.values(3,1),80)))==0);
real ref_at_one=0.427583576155807;
assert(abs(evalf(uninterrupted.values(3,1))-ref_at_one)<0.002);
plot(symnumeric(next.t),symnumeric(next.values));

algebra H=builtin_algebra("quaternion");
ode held(t,element<H> q) {
    q'=0*q;
}
element<H> initial_q=1+2*H.i+3*H.j+4*H.k;
record algebra_flow=mpfdesolve(held,initial_q,[1;2],
    options(alpha="3/4",method="pi_trapezoid",steps=8,digits=60,retain_checkpoint=1));
assert(algebra_flow.dimension==4 && algebra_flow.completed);
assert(evalf(algebra_flow.values(2,4))==4);
record next_q=mpfderesume(held,algebra_flow.checkpoint,options(additional_steps=1));
assert(next_q.completed && evalf(next_q.values(2,4))==4);
mathdisplay(algebra_flow.values);

% A direct decimal source can distinguish a nearby order from exactly one.
record nearby=mpfdesolve(held,initial_q,[1;2],
    options(alpha=(0.9999999999999999999),steps=8,digits=70));
record unit=mpfdesolve(held,initial_q,[1;2],options(alpha=1,steps=8,digits=70));
assert(nearby.completed && nearby.operator=="caputo");
assert(unit.completed && unit.backend=="mpfr_ordinary_ode");
