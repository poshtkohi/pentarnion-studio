% Lower a checked model to exact scalar equations, then solve it natively.
ode decay(time, real v; real rate) {
    v' = -rate*v;
}
model = symode(decay);
model
display(symcode(model,"generated_decay"));
record simulation = symsolve(model,[1],options(rate=2,t0=0,t1=1,sample_step=0.05,method="bdf"));
assert(abs(simulation.values(end,1)-exp(-2))<1e-5);
figure(1,"Name","Symbolic model solved natively");
plot(simulation.t,simulation.values(:,1));
title("Scalar decay");
xlabel("Time");
ylabel("v");
