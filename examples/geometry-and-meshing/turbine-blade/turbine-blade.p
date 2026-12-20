% Spanwise loft of a cambered profile in millimetres.
% The quarter-chord station is the rotation axis for the tip section.
real pi_value=acos(-1);
real chord=24;
real span=30;
real camber=0.12;
real thickness=0.24;   % Thickness at mid-chord as a fraction of chord
real taper=0.68;
real twist=30*pi_value/180;
integer stations=24;
assert(camber>=0 && thickness>0 && taper>0 && stations>=12);

% Cosine-spaced points give extra resolution near the leading and trailing
% edges. The two sides meet at each end and the leading edge is rounder.
matrix outline=zeros(stations,2);
for (n=0:stations-1) {
    real angle=2*pi_value*n/stations;
    real u=(1+cos(angle))/2;
    real arc=4*camber*u*(1-u);
    real half_gap=0.5*thickness*sin(angle)*(1.35-0.7*u);
    outline(n+1,1)=chord*(u-0.25);
    outline(n+1,2)=chord*(arc+half_gap);
}
record root_section=cadpolygon(outline);
% Build a continuous twist in three stages. A modest turn per stage keeps
% corresponding chord stations aligned by the loft algorithm.
function record station_shape(record profile,real ratio,real rotation,real z) {
    record scaled=cadscale(profile,ratio);
    record turned=cadrotate(scaled,0,0,0,0,0,1,rotation);
    return cadtranslate(turned,0,0,z);
}
real a=1-(1-taper)/3;
real b=1-2*(1-taper)/3;
record lower=station_shape(root_section,a,twist/3,span/3);
record upper=station_shape(root_section,b,2*twist/3,2*span/3);
record tip_section=station_shape(root_section,taper,twist,span);
record first=cadloft(root_section,lower);
record second=cadloft(lower,upper);
record last=cadloft(upper,tip_section);
record blade=cadunion(cadunion(first,second),last);
assert(blade.solids==1);

% The ruled skin interpolates corresponding station points linearly. The
% determinant of that interpolation is a quadratic in the span fraction.
real scales=1+2*a^2+2*b^2+taper^2+(a+a*b+b*taper)*cos(twist/3);
real expected=root_section.area*span*scales/9;
display("Blade volume from sections and CAD (mm^3)",expected,blade.volume);
assert(abs(blade.volume-expected)/expected<1e-6);

% Add a mounting foot and a straight cooling passage.
real foot_height=3;
real bore=0.90;        % Radius of the passage
record platform=cadbox(-8,-4,-foot_height,28,12,foot_height);
record mounted=cadunion(platform,blade);
record cutter=cadcylinder(-0.3,1.7,-foot_height-1,bore,span+foot_height+2);
record part=caddifference(mounted,cutter);
% A full cylindrical cut is possible only while the drill stays inside.
real target=expected+platform.volume-pi_value*bore^2*(foot_height+span);
display("Finished volume (mm^3)",target,part.volume);
assert(part.solids==1 && abs(part.volume-target)/target<1e-6);

% Resolve the narrow wall locally around the bore. The rest of the blade
% uses a coarser tetrahedral mesh.
real h=1.3;
record grid=cadmesh(part,h,options(refine_box=[-1.7,0.3,-foot_height,1.1,3.1,span,0.52]));
display("Tetrahedra, minimum quality",grid.cell_count,grid.min_quality);
display("Mesh volume (mm^3)",grid.measure);
assert(grid.min_quality>0 && abs(grid.measure-part.volume)/part.volume<0.03);

figure(1);
clf();
cadplot(grid);
matrix extent=part.bounds;
xlim([extent(1)-1,extent(4)+1]);
ylim([extent(2)-1,extent(5)+1]);
zlim([extent(3)-1,extent(6)+1]);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1.1));
title("Twisted turbine blade");
figcamera(1,1,options(azimuth=-35,elevation=35));
