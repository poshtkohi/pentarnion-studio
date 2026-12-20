% A circular cylinder translates inside a filled square box.
% At each step the wall velocity is the time derivative of the ALE map.
boolean export_mp4=false;
record shape=caddifference(cadrectangle(0,0,1,1),caddisk(0.5,0.5,0.12));
record grid=cadmesh(shape,0.105,options(geometry_order=2));
record m=mpcomponent(mpmodel("Immersed cylinder"),"box",grid);
m=mpselect(m,"liquid","region");
m=mpselect(m,"post","boundary",options(box=[0.35,0.35,0,0.65,0.65,0]));
m=mpmaterial(m,"fluid","liquid",options(density=1,dynamic_viscosity=0.02));
m=mpphysics(m,"laminar_flow","flow");
m=mpboundary(m,"flow","post","moving_wall");
record sol=mpale(m,options(times=linspace(0,1,17),boundary="post",
    x="0.025*sin(6.283185307179586*t)",smoothing="elastic",scheme="bdf2"));
assert(sol.min_jacobian>0 && sol.gcl_error<1e-8);
record quarter=mpframe(sol,5);
assert(abs(quarter.measure-sol.measure)<1e-7);
record particle=mppathline(sol,[0.73,0.5],options(step=0.03125,max_steps=40));
matrix track=particle.points;
assert(size(track,1)>10 && norm(track(:,1)-0.73)>1e-5);
display("Final particle position (m)",track(end,:));
display("Minimum Jacobian and volume defect",sol.min_jacobian,sol.gcl_error);

% Use identical spatial and speed limits throughout the optional movie.
if (export_mp4) {
    figure(8);
    clf();
    record clip=moviecreate(8,options(fps=8,max_frames=17));
    for (jframe=1:17) {
        mpplot(mpframe(sol,jframe),options(quantity="speed"));
        axis("equal");
        xlim([0,1]);
        ylim([0,1]);
        plotstyle(options(context_visible=false,legend_visible=false,color_limits=[0,0.2]));
        title("Speed (m/s)");
        moviecapture(clip);
    }
    record saved=movieexport(clip,"oscillating-cylinder.mp4",
        options(format="mp4",width=600,height=600,fps=8,overwrite=1));
    display("Saved",saved.path);
    movieclose(clip);
}

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="speed",vectors="velocity",max_arrows=42));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Fluid speed (m/s)");
subplot(1,2,2);
plot(particle.times,1000*(track(:,1)-0.73));
plotstyle(options(context_visible=false,legend_visible=false,line_width=2));
xlabel("Time (s)");
ylabel("Horizontal shift (mm)");
title("Particle near the cylinder");
