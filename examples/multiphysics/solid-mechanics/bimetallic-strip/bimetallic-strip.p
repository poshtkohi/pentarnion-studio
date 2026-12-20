% Two bonded layers of equal thickness and stiffness share one displacement.
% The upper layer expands twice as much as the lower layer when heated.
record layers=cadfragment(cadrectangle(0,0,8,1),cadrectangle(0,0,8,0.5));
record grid=cadmesh(layers,0.25);
record m=mpcomponent(mpmodel("Bimetallic strip"),"strip",grid);
m=mpselect(m,"lower","region",options(box=[0,0,0,8,0.5,0]));
m=mpselect(m,"upper","region",options(box=[0,0.5,0,8,1,0]));
m=mpselect(m,"clamp","boundary",options(box=[0,0,0,0,1,0]));
m=mpmaterial(m,"first","lower",options(young_modulus=1e9,poisson_ratio=0));
m=mpmaterial(m,"second","upper",options(young_modulus=1e9,poisson_ratio=0));
m=mpphysics(m,"heat_transfer","T",options(conductivity=2,initial=300));
m=mpboundary(m,"T","clamp","fixed",options(value=400,unit="K"));
record heat=mpsolve(mpstudy(m,"T",options(order=2)));

% The two alpha values follow the material assignment order.
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_stress"));
m=mpboundary(m,"u","clamp","fixed");
m=mpcoupling(m,"thermal_expansion","T","u",options(alpha=[1e-5,2e-5],
    reference_temperature=300,solution=heat));
record sol=mpsolve(mpstudy(m,"u",options(order=2)));
% Solve on the same mesh with linear displacement for comparison.
record linear=mpsolve(mpstudy(m,"u",options(order=1)));

% For equal layers, moment balance gives kappa=1.5*delta_alpha*delta_T/h.
real curvature=1.5*(2e-5-1e-5)*100/1;
matrix x=reshape(linspace(0,8,41),41,1);
matrix u=mpprobe(sol,[x,0.5*ones(41,1)]);
matrix p1=mpprobe(linear,[x,0.5*ones(41,1)]);
matrix reference=-0.5*curvature*(x.^2);
real relative=abs(u(end,2)/reference(end)-1);
assert(sol.converged==1 && relative<0.15);
display("Vertical tip motion and beam estimate (m)",u(end,2),reference(end));
display("Relative difference",relative);

% Optional, one-second illustration of a linear load ramp.
% Change the scale only. The colours continue to show the final solution.
boolean export_mp4=false;
if (export_mp4 && uicapabilities().mp4) {
    figure(8);
    clf();
    record clip=moviecreate(8,options(fps=10,max_frames=10));
    for (frame=1:10) {
        mpplot(sol,options(quantity="displacement_y",deformation_scale=20*frame/10,show_original=true));
        axis([-0.25,8.5,-1.4,1.4]);
        plotstyle(options(context_visible=false,legend_visible=false));
        title("Bending under a rising thermal load");
        xlabel("x (m)");
        ylabel("y (m)");
        moviecapture(clip);
    }
    record saved=movieexport(clip,"bimetallic-strip.mp4",
        options(format="mp4",width=640,height=300,fps=10,overwrite=1));
    assert(saved.frames==10);
    display("Saved",saved.path);
    movieclose(clip);
}

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="displacement_y",deformation_scale=20,show_original=true));
% Fit the slender strip to the panel with independent x and y scales.
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Vertical motion (m), 20x");
subplot(1,2,2);
plot(x,1000*p1(:,2));
hold("on");
plot(x,1000*u(:,2));
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Linear","Quadratic",options(position=[0.29,0.22],columns=2,font_size=10));
xlabel("x (m)");
ylabel("Vertical displacement (mm)");
title("Thermal bending");
