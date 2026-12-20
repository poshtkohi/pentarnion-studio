% Extrude a right triangle. Its area is 1 and the thickness is 0.5.
record profile=cadpolygon([0,0;2,0;0,1]);
record prism=cadextrude(profile,0,0,0.5);
assert(abs(prism.volume-0.5)<1e-8);

% Rotate by a quarter turn around z, then move the prism. Volume stays fixed.
real half_turn=acos(-1);
record turned=cadrotate(prism,0,0,0,0,0,1,half_turn/2);
record offset=cadtranslate(turned,1,0,0);
assert(abs(offset.volume-prism.volume)<1e-8);

% Revolve a rectangle around y. Half a turn produces half of a hollow cylinder.
record sleeve=cadrevolve(cadrectangle(1,0,1,1),0,0,0,0,1,0,half_turn);
assert(abs(sleeve.volume-1.5*half_turn)<1e-7);

% A loft joins two different circular sections. A sweep follows a path.
record base_section=caddisk(0,0,1);
record end_section=cadtranslate(caddisk(0,0,0.5),0,0,2);
record taper=cadloft(base_section,end_section);
record straight=cadsweep(base_section,[0,0,0;0,0,2]);
assert(taper.volume>0 && taper.volume<straight.volume);
assert(abs(straight.volume-2*half_turn)<1e-7);
display("Prism, sleeve, loft and sweep",offset.volume,sleeve.volume,taper.volume,straight.volume);

figure(1);
clf();
subplot(2,2,1);
cadplot(offset,0.18);
title("Extrusion");
subplot(2,2,2);
cadplot(sleeve,0.23);
title("Revolution");
subplot(2,2,3);
cadplot(taper,0.2);
title("Loft");
subplot(2,2,4);
cadplot(straight,0.2);
title("Sweep");
