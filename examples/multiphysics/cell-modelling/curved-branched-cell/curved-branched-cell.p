% A scaled cell body with a bifurcating process and a western extension.
% Each tapered segment starts inside its parent. A rotation maps the
% positive z axis onto the segment direction.
function record process_segment(matrix a, matrix b, real r0, real r1) {
    real dx=b(1)-a(1);
    real dy=b(2)-a(2);
    real dz=b(3)-a(3);
    real distance=sqrt(dx*dx+dy*dy+dz*dz);
    record taper=cadcone(0,0,0,r0,r1,distance);
    record oriented=cadrotate(taper,0,0,0,-dy,dx,0,acos(dz/distance));
    return cadtranslate(oriented,a(1),a(2),a(3));
}
record soma=cadsphere(0,0,0,1.4);
% Round the junction to keep curved elements well shaped at the fork.
record stem=cadunion(soma,process_segment([0.8,0,0],[2.65,0,0],0.8,0.65));
record trunk=cadunion(stem,cadsphere(2.65,0,0,0.75));
record upper=cadunion(trunk,process_segment([2.65,0,0],[4,1.6,0.4],0.6,0.52));
record lower=cadunion(upper,process_segment([2.65,0,0],[4.4,-1.4,-0.3],0.6,0.52));
record body=cadunion(lower,process_segment([-0.8,0,0],[-3.4,-0.9,0.2],0.8,0.6));
record grid=cadmesh(body,0.32,options(geometry_order=2));
assert(body.solids==1 && grid.min_quality>0);

% An uneven concentration diffuses and is removed locally at 0.6 per second.
% A sealed exterior leaves only this linear sink in the inventory equation.
record m=mpcomponent(mpmodel("Tracer loss"),"cell",grid);
m=mpselect(m,"fluid","region");
m=mpmaterial(m,"cytoplasm","fluid");
m=mpphysics(m,"transport_diluted_species","u",options(diffusivity=0.8,
    initial="1-0.7*tanh(1.5*x)",source="-0.6*u"));
real dt=0.1;
record study=mpstudy(m,"u",options(order=2,type="transient",step=dt,end_time=0.6,
    tolerance=1e-8));
record sol=mpsolve(study);

% Backward Euler gives the same inventory recurrence on any sealed shape.
matrix prediction=sol.stored(1)*exp(-log(1+0.6*dt)*sol.times/dt);
matrix error_max=max(abs(sol.stored-prediction))/sol.stored(1);
matrix probes=mpprobe(sol,[-2.2,-0.48,0.11;0,0,0;3.45,0.95,0.24]);
assert(error_max(1)<1e-6 && abs(sol.measure/body.volume-1)<0.04);
assert(probes(end,1)>probes(end,2) && probes(end,2)>probes(end,3));
display("Relative inventory error and relative volume error",error_max(1),abs(sol.measure/body.volume-1));
display("West process, soma and upper process",probes(end,:));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=160,elevation=45));
title("Tracer at 0.6 s (mol/m^3)");
subplot(1,2,2);
plot(sol.times,probes(:,1));
hold("on");
plot(sol.times,probes(:,2));
plot(sol.times,probes(:,3));
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("West","Soma","Upper",options(position=[0.5,0.28],columns=3,font_size=9));
xlabel("Time (s)");
ylabel("Concentration (mol/m^3)");
title("From process to process");
