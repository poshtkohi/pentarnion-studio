% A line of tapered fins conducts heat from a powered base to cold tips.
% Model dimensions are in millimetres. Increasing fin_count reduces the pitch.
integer fin_count=6;
real width=30;
real depth=20;
real base=3;
real fin_height=12;
real root_width=2.4;
real tip_width=1.6;
real pitch=width/fin_count;
real height=base+fin_height;
assert(pitch>root_width && root_width>=tip_width && tip_width>0);

% Walk the silhouette counterclockwise, returning along the top from right to
% left. This forms a connected plate and fins with no internal contact faces.
matrix outline=zeros(4*fin_count+4,2);
outline(2,1)=width;
outline(3,1)=width;
outline(3,2)=base;
for (n=1:fin_count) {
    real mid=width-(n-0.5)*pitch;
    integer row=4*n;
    outline(row,1)=mid+root_width/2;
    outline(row,2)=base;
    outline(row+1,1)=mid+tip_width/2;
    outline(row+1,2)=height;
    outline(row+2,1)=mid-tip_width/2;
    outline(row+2,2)=height;
    outline(row+3,1)=mid-root_width/2;
    outline(row+3,2)=base;
}
outline(4*fin_count+4,2)=base;
record section=cadpolygon(outline);
record upright=cadrotate(section,0,0,0,1,0,0,acos(-1)/2);
record sink=cadextrude(upright,0,depth,0);
real expected=depth*(width*base+fin_count*fin_height*(root_width+tip_width)/2);
assert(sink.solids==1 && abs(sink.volume-expected)<1e-7);

% Planar facets allow an independent volume check on the tetrahedra.
real h=1.6;
record grid=cadmesh(sink,h);
assert(grid.min_quality>0 && abs(grid.measure-expected)<1e-7);
display("Volume (mm^3), surface area (mm^2)",sink.volume,sink.area);
display("Tetrahedra, minimum quality",grid.cell_count,grid.min_quality);

% Find each isothermal fin tip and the heated underside by their z ranges.
matrix groups=cadgroups(grid,"boundary");
matrix tips=zeros(fin_count,1);
integer found=0;
real underside=0;
for (face_id=1:size(groups,1)) {
    if (abs(groups(face_id,5)-height)<1e-8 && abs(groups(face_id,8)-height)<1e-8) {
        found=found+1;
        tips(found,1)=groups(face_id,1);
    }
    if (abs(groups(face_id,5))<1e-8 && abs(groups(face_id,8))<1e-8) {
        underside=groups(face_id,1);
    }
}
assert(found==fin_count && underside>0);

% Solve for steady temperature rise above the clamped tips. The underside
% receives power uniformly. All other faces have zero heat flux.
native function real no_generation(real x,real y,real z) {
    return 0.0;
}
real power=25;            % W
real conductivity=0.20;   % W/(mm K), equivalent to 200 W/(m K)
real heat_input=power/(width*depth);
record thermal=femsolve3(grid.vertices,grid.cells,@no_generation,
    options(order=1,boundary=grid.boundary,dirichlet_groups=tips,
            diffusion=conductivity,neumann_flux=[underside,heat_input]));
assert(thermal.converged==1 && thermal.essential_dofs>0);
matrix highest=max(thermal.dof_values);
real peak=highest(1);
assert(peak>0);
display("Peak nodal temperature rise (K)",peak);

figure(1);
clf();
cadplot(grid);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1.1));
title("Tapered heat sink");
figcamera(1,1,options(azimuth=-32,elevation=28));
