% Two overlapping pads share half a unit of length.
record left_pad=cadbox(0,0,0,1.5,1,1);
record right_pad=cadbox(1,0,0,1.5,1,1);
record joined=cadunion(left_pad,right_pad);
record overlap=cadintersect(left_pad,right_pad);
assert(abs(overlap.volume-0.5)<1e-8);
assert(abs(joined.volume+overlap.volume-left_pad.volume-right_pad.volume)<1e-8);

% The drill extends past both ends of the solid to make a through-hole.
real radius=0.2;
record drill=cadcylinder(1.25,0.5,-0.1,radius,1.2);
record part=caddifference(joined,drill);
real volume_expected=2.5-acos(-1)*radius^2;
assert(abs(part.volume-volume_expected)<1e-8);

% The surface is a skin of triangles. A separate mesh fills the interior.
record skin=cadmesh(part,0.16,options(mode="surface"));
record filled=cadmesh(part,0.22,options(mode="volume",optimize=1));
assert(size(skin.vertices,2)==3 && size(skin.cells,2)==3);
assert(size(filled.cells,2)==4 && filled.min_quality>0);
assert(abs(filled.measure-part.volume)<0.03);
display("CAD and mesh volumes",part.volume,filled.measure);
display("Surface triangles, volume tetrahedra",skin.cell_count,filled.cell_count);
figure(1);
clf();
cadplot(skin);
title("Drilled solid");
