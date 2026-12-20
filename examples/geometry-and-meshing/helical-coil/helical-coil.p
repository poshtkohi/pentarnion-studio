% A wire of circular section follows a helix approximated by straight chords.
% Lengths are in millimetres. The pitch is the axial advance per complete turn.
real pi_value=acos(-1);
real radius=5;
real pitch=4.5;
real wire=0.8;   % Wire radius
integer turns=3;
integer steps=20;
integer segments=turns*steps;
assert(radius>wire && pitch>2*wire && steps>=8);

% Include the final point one full pitch above the preceding turn.
matrix path=zeros(segments+1,3);
for (n=0:segments) {
    real angle=2*pi_value*n/steps;
    path(n+1,1)=radius*cos(angle);
    path(n+1,2)=radius*sin(angle);
    path(n+1,3)=pitch*n/steps;
}

% Rotate the profile normal from +z onto the first chord. The rotation
% axis is the cross product between +z and that chord.
real dx=path(2,1)-path(1,1);
real dy=path(2,2)-path(1,2);
real dz=path(2,3)-path(1,3);
real chord=sqrt(dx*dx+dy*dy+dz*dz);
record section=caddisk(0,0,wire);
record normal_section=cadrotate(section,0,0,0,-dy,dx,0,acos(dz/chord));
record start_section=cadtranslate(normal_section,radius,0,0);
record coil=cadsweep(start_section,path);
assert(coil.solids==1);

% The ideal helix is slightly longer than its polygonal approximation.
real ideal=turns*sqrt((2*pi_value*radius)^2+pitch^2);
real length_mm=segments*chord;
real volume=pi_value*wire^2*length_mm;
display("Smooth length, chord length (mm)",ideal,length_mm);
display("Predicted and measured volume (mm^3)",volume,coil.volume);
assert(length_mm<ideal && (ideal-length_mm)/ideal<0.03);
assert(abs(coil.volume-volume)/volume<0.01);

% Mesh straight elements inside the curved wire and check the volume loss.
real h=0.46;
record grid=cadmesh(coil,h);
display("Tetrahedra, minimum quality",grid.cell_count,grid.min_quality);
display("Meshed volume (mm^3)",grid.measure);
assert(grid.min_quality>0 && abs(grid.measure-coil.volume)/coil.volume<0.1);

% Find both terminal caps by symmetry and position. Each disk has a
% narrow y extent since the first and last tangents point mostly along y.
matrix groups=cadgroups(grid,"boundary");
real ground=0;
real inlet=0;
integer caps=0;
for (face=1:size(groups,1)) {
    real center_x=(groups(face,3)+groups(face,6))/2;
    real center_z=(groups(face,5)+groups(face,8))/2;
    real width_y=groups(face,7)-groups(face,4);
    if (center_x>radius-wire && width_y<wire) {
        if (abs(center_z)<wire/4) {
            ground=groups(face,1);
            caps=caps+1;
        }
        if (abs(center_z-pitch*turns)<wire/4) {
            inlet=groups(face,1);
            caps=caps+1;
        }
    }
}
assert(caps==2 && ground>0 && inlet>0);

% Illustrative copper conductivity in S/mm and inward current in A/mm^2.
% Ground the first cap. The remaining lateral surface is insulated.
native function real no_source(real x,real y,real z) {
    return 0.0;
}
real conductivity=58000;
real current_density=0.5;
record conduction=femsolve3(grid.vertices,grid.cells,@no_source,
    options(order=1,diffusion=conductivity,boundary=grid.boundary,
            dirichlet_groups=ground,neumann_flux=[inlet,current_density]));
assert(conduction.converged==1);
matrix highest=max(conduction.dof_values);
real peak_mv=1000*highest(1);
real straight_mv=1000*current_density*length_mm/conductivity;
display("Peak nodal voltage, straight wire estimate (mV)",peak_mv,straight_mv);
assert(abs(peak_mv-straight_mv)/straight_mv<0.1);

figure(1);
clf();
cadplot(grid);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1.0));
title("Helical coil");
figcamera(1,1,options(azimuth=-40,elevation=24));
