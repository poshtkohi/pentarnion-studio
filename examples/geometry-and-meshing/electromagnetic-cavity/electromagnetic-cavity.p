% Vacuum coaxial resonator with perfectly conducting, shorted ends.
% The model uses mm. A 270-degree sector exposes the inner conductor.
real inner_radius=6.0;
real outer_radius=16.0;
real cavity_length=28.0;
real pi=acos(-1);
real sector_angle=1.5*pi;
assert(outer_radius>inner_radius && inner_radius>0 && cavity_length>0);

% Rotate the meridian into the xz plane and sweep it around the z axis.
record strip=cadrectangle(inner_radius,0,outer_radius-inner_radius,cavity_length);
record meridian=cadrotate(strip,0,0,0,1,0,0,pi/2);
record vacuum=cadrevolve(meridian,0,0,0,0,0,1,sector_angle);
real sector_volume=0.5*sector_angle*(outer_radius^2-inner_radius^2)*cavity_length;
assert(vacuum.solids==1 && abs(vacuum.volume/sector_volume-1)<1e-8);
record grid=cadmesh(vacuum,2.8);
assert(abs(grid.measure/vacuum.volume-1)<0.02 && grid.min_quality>0);

% The TEM mode uses a transverse potential proportional to log(r).
% Check the harmonic function on the tetrahedral mesh. Impose the exact
% potential on every boundary, including the two artificial cut planes.
native function real no_charge(real x,real y,real z) {
    return 0.0;
}
native function real transverse(real x,real y,real z,real a,real b) {
    return log(b/sqrt(x*x+y*y))/log(b/a);
}
record field_check=femsolve3(grid.vertices,grid.cells,@no_charge,
    options(order=2,boundary=grid.boundary,parameters=options(a=inner_radius,b=outer_radius),
            dirichlet=@transverse,exact=@transverse));
real rms_error=field_check.l2_error/sqrt(grid.measure);
assert(field_check.converged==1 && rms_error<0.002);

% The first TEM standing wave of the complete resonator has a half
% wavelength along z. Convert length to metres and frequency to GHz.
real speed_m_s=299792458.0;
real frequency_ghz=speed_m_s/(2*cavity_length*1e-3)*1e-9;
display("First TEM resonance (GHz)",frequency_ghz);
display("Transverse potential RMS error",rms_error);
display("Tetrahedra and minimum quality",grid.cell_count,grid.min_quality);

figure(1);
clf();
cadplot(grid);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1.1));
title("Coaxial cavity");
figcamera(1,1,options(azimuth=-135,elevation=30));
