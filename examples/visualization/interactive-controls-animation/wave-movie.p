% Draw each instant in two panels, then capture the entire figure exactly once.
% Set save_files=true to export into the current project/worksheet directory.
boolean save_files=false;
integer frame_count=24;
real fps=12.0;
matrix axis_samples=linspace(-2,2,41);
matrix section_samples=linspace(-2,2,161);
matrix section_radius_squared=section_samples.*section_samples;
record frame_style=options(font_family="serif",font_size=12,line_width=2.2,
    colors=[0.08,0.38,0.41],legend_visible=0);
[matrix X,matrix Y]=meshgrid(axis_samples,axis_samples);
matrix radius_squared=X.*X+Y.*Y;
figure(42,"Name","Wave and centre-line section");
record clip=moviecreate(42,options(fps=fps,max_frames=24));
for (frame=1:frame_count) {
    real phase=6.283185307179586*(frame-1)/frame_count;
    realmatrix Z=cos(radius_squared-phase);
    subplot(1,2,1);
    surf(axis_samples,axis_samples,Z);
    % Bring the camera back to the same view as the wave completes its cycle.
    figcamera(42,1,options(azimuth=-45.0+18.0*sin(phase),elevation=29.0+5.0*cos(phase)));
    if (frame==1) {
        plotstyle(frame_style);
        title("Radial wave");
        xlabel("$x$"); ylabel("$y$"); zlabel("$z$");
        axis([-2,2,-2,2,-1.05,1.05]);
    }
    subplot(1,2,2);
    plot(section_samples,cos(section_radius_squared-phase));
    if (frame==1) {
        plotstyle(frame_style);
        title("Cross-section");
        xlabel("$x$"); ylabel("$z(x,0,t)$");
        axis([-2,2,-1.05,1.05]);
    }
    moviecapture(clip);
}
record summary=movieinfo(clip);
assert(summary.frames==frame_count && summary.duration_seconds==2);
if (save_files) {
    movieexport(clip,"wave-demo.avi",options(format="avi",width=960,height=540,fps=fps));
    if (uicapabilities().mp4) {
        movieexport(clip,"wave-demo.mp4",options(format="mp4",width=960,height=540,fps=fps));
    }
    movieexport(clip,"wave-demo-frames",options(format="png",width=960,height=540,fps=fps));
}
record capability=uicapabilities();
if (capability.player) { movieplay(clip); }
