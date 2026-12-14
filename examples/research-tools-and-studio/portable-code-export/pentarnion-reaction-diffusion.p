% Periodic reaction–diffusion on a rectangular grid. x varies fastest
% in the stored field. A single discrete Fourier mode gives an independent
% check of the diffusion stencil, coefficient ordering and IMEX time stepping.
use_algebra("A_gamma",gamma=1);
clear;
close("all");

real pi_value=acos(-1.0);
real rate=.2;
real diffusion_x=.016;
real diffusion_y=.008;
real step=.005;
integer count=20;
matrix x=(0:15)/16;
matrix y=(0:11)/12;
[matrix X,matrix Y]=meshgrid(x,y);
matrix mode=cos(2*pi_value*X).*sin(2*pi_value*Y);
pentarnion amplitudes=1+i-.5*j+.4*k-.3*ell;
pentarnionmatrix initial=mode*amplitudes;

native function pentarnion reaction(pentarnion p,real t,real s1,real s2,real rate){
    return -rate*p;
}

record field=pdesolve2(reaction,x,y,initial,options(
    parameters=options(rate=rate),boundary="periodic",length_x=1.0,length_y=1.0,
    diffusion_x=diffusion_x,diffusion_y=diffusion_y,t1=count*step,
    time_step=step,sample_step=.025,integrator="imex_euler"));
real lambda=4*diffusion_x*16^2*sin(pi_value/16)^2
    +4*diffusion_y*12^2*sin(pi_value/12)^2;
real ratio=((1-rate*step)/(1+step*lambda))^count;
matrix errors=zeros(1,5);
for(coordinate=0:4){
    matrix first=pdeslice(field,1,coordinate);
    matrix last=pdeslice(field,numel(field.t),coordinate);
    assert(norm(first-mode.*coeff(amplitudes,coordinate),"fro")<1e-12);
    errors(coordinate+1)=norm(last-first.*ratio,"fro");
    assert(errors(coordinate+1)<1e-9);
}
assert(numel(field.t)==5);
display("Five final coefficient errors against the discrete Fourier mode",errors);
figure(33,"Name","Pentarnion reaction–diffusion","NumberTitle","off");
subplot(1,2,1);imagesc(x,y,pdeslice(field,1,1));title("Initial $i$ component");
xlabel("$s_1$");ylabel("$s_2$");
subplot(1,2,2);imagesc(x,y,pdeslice(field,numel(field.t),1));title("Final $i$ component");
xlabel("$s_1$");ylabel("$s_2$");
exportgraphics("figures/pentarnion-reaction-diffusion.png",options(
    width_cm=16,height_cm=7,dpi=200,layout="compact",overwrite=1,create_directory=1));
display("PORTABLE_PENTARNION_REACTION_DIFFUSION_PASS");
