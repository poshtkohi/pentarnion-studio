% Idealised cell with four primary processes and two bifurcations.
% Each micrometre in the geometry example becomes one model metre.
% Fragment the complete body to retain a shared nuclear boundary.
real nucleus_radius=2.1;
real h=0.98;
assert(nucleus_radius>0 && nucleus_radius<5);

% Each tapered segment starts on the positive z axis. Rotate it onto the
% vector from a to b, then translate its base to a. The segments used
% here all have a nonzero projection into the xy plane.
function record branch_segment(matrix a, matrix b, real r0, real r1) {
    real dx=b(1)-a(1);
    real dy=b(2)-a(2);
    real dz=b(3)-a(3);
    real length_m=sqrt(dx*dx+dy*dy+dz*dz);
    record taper=cadcone(0,0,0,r0,r1,length_m);
    record oriented=cadrotate(taper,0,0,0,-dy,dx,0,acos(dz/length_m));
    return cadtranslate(oriented,a(1),a(2),a(3));
}

% Overlap the soma and each parent, and embed each daughter in its parent.
record soma=cadsphere(0,0,0,5);
record east=cadunion(soma,branch_segment([3,0,0],[11,0,1],1.25,0.91));
record east_a=cadunion(east,branch_segment([10.12,0,0.89],[16,4,3],0.72,0.48));
record east_b=cadunion(east_a,branch_segment([10.12,0,0.89],[17,-3,0],0.72,0.48));

record west=cadunion(east_b,branch_segment([-3,0,0],[-10,1,0],1.25,0.91));
record west_a=cadunion(west,branch_segment([-9.23,0.89,0],[-15,4,2],0.72,0.48));
record west_b=cadunion(west_a,branch_segment([-9.23,0.89,0],[-14,-3,-2],0.72,0.48));

record north=cadunion(west_b,branch_segment([0,3,0],[1,12,-1],1.25,0.58));
record cell_body=cadunion(north,branch_segment([0,-3,0],[-2,-13,2],1.25,0.58));
assert(cell_body.solids==1);

% Nucleus and two vesicles sit wholly inside the soma.
record nucleus=cadsphere(0,0,0,nucleus_radius);
record organelles=cadunion(cadsphere(-3.4,0,0,0.77),cadsphere(3.4,0,0,0.77));
record inclusions=cadunion(nucleus,organelles);
record shape=cadfragment(cell_body,inclusions);
record grid=cadmesh(shape,h,options(refine_box=[-4.2,-1,-1,4.2,1,1,0.5]));
matrix groups=cadgroups(grid,"region");
matrix walls=cadgroups(grid,"interface");
assert(shape.solids==4 && size(groups,1)==4 && size(walls,1)==3);
assert(grid.min_quality>0 && abs(grid.measure/shape.volume-1)<0.08);

% Columns 3 and 6 are the minimum and maximum x coordinates.
% Only the cytoplasm spans the branches. Each vesicle is on one side.
real body_tag=0;
real nuclear_tag=0;
real vesicle_l=0;
real vesicle_r=0;
for (n=1:4) {
    if (groups(n,6)>10) {
        body_tag=groups(n,1);
    } else {
        if (groups(n,6)<0) {
            vesicle_l=groups(n,1);
        } else {
            if (groups(n,3)>0) { vesicle_r=groups(n,1); }
            else { nuclear_tag=groups(n,1); }
        }
    }
}
assert(body_tag>0 && nuclear_tag>0 && vesicle_l>0 && vesicle_r>0);
record m=mpcomponent(mpmodel("Branched cell"),"body",grid);
m=mpselect(m,"fluid","region",options(tags=body_tag));
m=mpselect(m,"nucleus","region",options(tags=nuclear_tag));
m=mpselect(m,"west","region",options(tags=vesicle_l));
m=mpselect(m,"east","region",options(tags=vesicle_r));
m=mpselect(m,"envelope","interface",options(box=[-2.2,-2.2,-2.2,2.2,2.2,2.2]));
m=mpselect(m,"left_wall","interface",options(box=[-4.2,-1,-1,-2.5,1,1]));
m=mpselect(m,"right_wall","interface",options(box=[2.5,-1,-1,4.2,1,1]));
m=mpmaterial(m,"cytosol","fluid");
m=mpmaterial(m,"interior","nucleus");
m=mpmaterial(m,"vesicle_w","west");
m=mpmaterial(m,"vesicle_e","east");

% A prescribed initial gradient favours the eastern vesicle. Each wall
% couples its own volume concentration exclusively to the cytoplasm.
m=mpfield(m,"u","equation",options(selection="fluid",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial="1+0.04*x",capacity=1,capacity_unit="1"));
m=mpequation(m,"u",options(diffusion="1"));
m=mpfield(m,"nuc","equation",options(selection="nucleus",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpequation(m,"nuc",options(diffusion="0.5"));
m=mpfield(m,"vw","equation",options(selection="west",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpequation(m,"vw",options(diffusion="0.5"));
m=mpfield(m,"ve","equation",options(selection="east",unit="mol/m^3",
    source_unit="mol/(m^3*s)",initial=0,capacity=1,capacity_unit="1"));
m=mpequation(m,"ve",options(diffusion="0.5"));
m=mptransfer(m,"envelope","u","nuc","0.1*(u-nuc)","mol/(m^2*s)");
m=mptransfer(m,"left_wall","u","vw","0.4*(u-vw)","mol/(m^2*s)");
m=mptransfer(m,"right_wall","u","ve","0.4*(u-ve)","mol/(m^2*s)");
record sol=mpsolve(mpstudy(m,"u,nuc,vw,ve",options(type="transient",domains=1,method="bdf2",
    end_time=1,step=0.125,save_every=1,tolerance=1e-9,absolute_tolerance=1e-11)));
record inside=mpresult(sol,"nuc");
record western=mpresult(sol,"vw");
record eastern=mpresult(sol,"ve");
matrix total=sol.stored+inside.stored+western.stored+eastern.stored;
matrix drift=max(abs(total/total(1)-1));
matrix mismatch=max(abs(sol.exchange+inside.exchange+western.exchange+eastern.exchange));
real volume=sol.measure+inside.measure+western.measure+eastern.measure;
assert(abs(volume/grid.measure-1)<1e-8 && drift(1)<1e-8 && mismatch(1)<1e-8);
assert(mpaverage(inside)>0 && mpaverage(western)>mpaverage(inside));
assert(mpaverage(eastern)>mpaverage(western));
display("Tetrahedra and internal triangles",grid.cell_count,grid.interface_count);
display("Nucleus, west and east means (mol/m^3)",mpaverage(inside),mpaverage(western),mpaverage(eastern));
display("Maximum relative inventory error",drift(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol);
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=-10,elevation=68));
title("Cytoplasm at 1 s (mol/m^3)");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(sol.times,eastern.stored/eastern.measure);
hold("on");
plot(sol.times,western.stored/western.measure);
plot(sol.times,inside.stored/inside.measure);
hold("off");
legend("East","West","Nucleus",options(location="northwest",columns=1,font_size=9));
xlabel("Time (s)");
ylabel("Mean concentration (mol/m^3)");
title("Three enclosed regions");
