% Sample the involute flanks of an external spur gear. Lengths are in mm.
integer teeth=18;
real module_mm=2;
real thickness=6;
real pi_value=acos(-1);
real alpha=20*pi_value/180;
integer samples=4;     % Straight intervals along each involute flank
real pitch=module_mm*teeth/2;
real base=pitch*cos(alpha);
real tip=pitch+module_mm;
real root_radius=pitch-1.25*module_mm;
real step_angle=2*pi_value/teeth;
real half_base=step_angle/4+tan(alpha)-alpha;
assert(root_radius>0 && root_radius<base && half_base<step_angle/2 && samples>=2);

% At radius r, rolling a tangent from the base circle sweeps a polar
% angle t-atan(t). Mirror this flank around the tooth centreline.
integer count=2*samples+6;
matrix radii=zeros(count,1);
matrix angles=zeros(count,1);
radii(1)=root_radius;
angles(1)=-half_base;
for (n=0:samples) {
    real r=base+(tip-base)*n/samples;
    real t=sqrt((r/base)^2-1);
    real half_width=half_base-t+atan(t);
    assert(half_width>0);
    radii(2+n)=r;
    angles(2+n)=-half_width;
    radii(count-2-n)=r;
    angles(count-2-n)=half_width;
}
% Include a midpoint on the top land and in the valley between teeth.
radii(samples+3)=tip;
radii(count-1)=root_radius;
angles(count-1)=half_base;
radii(count)=root_radius;
angles(count)=step_angle/2;

% Rotate the tooth around the centre and accumulate the polygon area.
matrix outline=zeros(teeth*count,2);
real area2=0;
for (tooth=0:teeth-1) {
    for (point=1:count) {
        integer row=tooth*count+point;
        real angle=tooth*step_angle+angles(point);
        outline(row,1)=radii(point)*cos(angle);
        outline(row,2)=radii(point)*sin(angle);
        if (row>1) {
            area2=area2+outline(row-1,1)*outline(row,2)-outline(row-1,2)*outline(row,1);
        }
    }
}
integer last=teeth*count;
area2=area2+outline(last,1)*outline(1,2)-outline(last,2)*outline(1,1);

% Drill a centre bore and six equally spaced lightening holes.
real bore=4.5;
real hole_orbit=10;    % Distance from the shaft axis to a hole centre
real hole=2.5;
integer holes=6;
assert(bore+hole<hole_orbit && hole_orbit+hole<root_radius);
assert(hole_orbit*sin(pi_value/holes)>hole);
record profile=caddifference(cadpolygon(outline),caddisk(0,0,bore));
for (index=0:holes-1) {
    real phase=2*pi_value*index/holes;
    record drill=caddisk(hole_orbit*cos(phase),hole_orbit*sin(phase),hole);
    profile=caddifference(profile,drill);
}
record gear=cadextrude(profile,0,0,thickness);
real expected=(area2/2-pi_value*(bore^2+holes*hole^2))*thickness;
assert(gear.solids==1 && abs(gear.volume-expected)/expected<1e-7);

% The polygonal perimeter is exact for this CAD model. Approximating
% the drilled arcs by straight facets causes a small volume discrepancy.
real h=1.5;
record grid=cadmesh(gear,h);
display("CAD volume, mesh volume (mm^3)",gear.volume,grid.measure);
display("Tetrahedra, minimum quality",grid.cell_count,grid.min_quality);
assert(grid.min_quality>0 && abs(grid.measure-expected)/expected<0.02);

figure(1);
clf();
cadplot(grid);
matrix extent=gear.bounds;
xlim([extent(1)-1,extent(4)+1]);
ylim([extent(2)-1,extent(5)+1]);
zlim([extent(3)-1,extent(6)+1]);
plotstyle(options(context_visible=false,legend_visible=false,line_width=1.0));
title("Involute spur gear");
figcamera(1,1,options(azimuth=-28,elevation=54));
