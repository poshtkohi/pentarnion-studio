% A hexagonal heat spreader with a triangular lattice of through-pores.
% All lengths are in mm. The pores and the outside wall are insulated.
real pitch=1.5;
real pore_radius=0.31*pitch;
real side=2.75*pitch;
real thickness=1.5;
real pi=acos(-1);
assert(pore_radius>0 && 2*pore_radius<pitch && thickness>0);
assert((side-2*pitch)*sqrt(3)/2>pore_radius);

% Flat-topped hexagon with a central pore and successive rings of 6 and 12.
real t=sqrt(3)/2;
matrix corners=side*[1,0;0.5,t;-0.5,t;-1,0;-0.5,-t;0.5,-t];
record section=cadpolygon(corners);
real pore_count=0;
for (q=-2:2) {
    for (s=-2:2) {
        if (abs(q+s)<=2) {
            real cx=pitch*(q+0.5*s);
            real cy=pitch*t*s;
            section=caddifference(section,caddisk(cx,cy,pore_radius));
            pore_count=pore_count+1;
        }
    }
}
record sample=cadextrude(section,0,0,thickness);
real gross_area=3*t*side^2;
real porosity=pore_count*pi*pore_radius^2/gross_area;
assert(pore_count==19 && sample.solids==1);
assert(abs(sample.volume-gross_area*(1-porosity)*thickness)<1e-7);

% A straight-sided mesh approximates each curved pore.
record grid=cadmesh(sample,0.22*pitch);
real mesh_porosity=1-grid.measure/(gross_area*thickness);
assert(grid.min_quality>0 && abs(mesh_porosity-porosity)<0.03);
display("Porosity from CAD and mesh",porosity,mesh_porosity);
display("Tetrahedra and minimum quality",grid.cell_count,grid.min_quality);

% Identify the bottom and top from geometric bounds. Both end plates
% prescribe temperature. Every other face receives zero normal flux.
matrix labels=cadgroups(grid,"boundary");
real cold=0;
real hot=0;
for (n=1:size(labels,1)) {
    if (abs(labels(n,5))<1e-8 && abs(labels(n,8))<1e-8) {
        cold=labels(n,1);
    }
    if (abs(labels(n,5)-thickness)<1e-8 && abs(labels(n,8)-thickness)<1e-8) {
        hot=labels(n,1);
    }
}
assert(cold>0 && hot>0 && cold!=hot);
native function real no_heat(real x,real y,real z) {
    return 0.0;
}
native function real axial(real x,real y,real z,real length_mm) {
    return z/length_mm;
}
record field_result=femsolve3(grid.vertices,grid.cells,@no_heat,
    options(boundary=grid.boundary,dirichlet_groups=[cold,hot],dirichlet=@axial,
            parameters=options(length_mm=thickness),exact=@axial));
real rms_error=field_result.l2_error/sqrt(grid.measure);
assert(field_result.converged==1 && rms_error<0.002);
display("Dimensionless temperature RMS error",rms_error);

figure(1);
clf();
cadplot(grid);
matrix extent=sample.bounds;
xlim([extent(1)-0.25*pitch,extent(4)+0.25*pitch]);
ylim([extent(2)-0.25*pitch,extent(5)+0.25*pitch]);
zlim([-0.5*pitch,thickness+0.5*pitch]);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1.1));
title("Porous heat spreader");
figcamera(1,1,options(azimuth=-20,elevation=72));
