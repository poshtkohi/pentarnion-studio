% Scaled mechanical test geometry. Two flat process ends allow pulling
% along x. The oblique process remains free. No biological units are fitted.
record soma=cadsphere(0,0,0,1);
record shaft=cadcylinder(0,0,0,0.36,4.4);
record process=cadtranslate(cadrotate(shaft,0,0,0,0,1,0,acos(-1)/2),-2.2,0,0);
record branch=cadrotate(cadcone(0,0,0,0.40,0.21,1.95),0,0,0,-1,0.25,0,acos(-1)-1.35);
record shape=cadunion(cadunion(soma,process),branch);
record nucleus=cadsphere(0,0,0,0.48);
record grid=cadmesh(cadfragment(shape,nucleus),0.30);
matrix groups=cadgroups(grid,"region");
assert(size(groups,1)==2 && grid.interface_count>0);
real inner_tag=groups(1,1);
real outer_tag=groups(2,1);
if (groups(1,6)>groups(2,6)) {
    inner_tag=groups(2,1);
    outer_tag=groups(1,1);
}
record base=mpcomponent(mpmodel("Pull test"),"cell",grid);
base=mpselect(base,"core","region",options(tags=inner_tag));
base=mpselect(base,"shell","region",options(tags=outer_tag));
base=mpselect(base,"anchor","boundary",options(box=[-2.2001,-0.4,-0.4,-2.1999,0.4,0.4]));
base=mpselect(base,"endface","boundary",options(box=[2.1999,-0.4,-0.4,2.2001,0.4,0.4]));

% The two regions are bonded. Change only the nuclear modulus between runs.
function record stretch_cell(record model,real modulus) {
    record m=mpmaterial(model,"cytoplasm","shell",options(young_modulus=1000,poisson_ratio=0.35));
    m=mpmaterial(m,"nucleus","core",options(young_modulus=modulus,poisson_ratio=0.35));
    m=mpphysics(m,"solid_mechanics","u",options(mode="3d"));
    m=mpboundary(m,"u","anchor","fixed");
    m=mpboundary(m,"u","endface","traction",options(value=[5,0,0],unit="Pa"));
    return mpsolve(mpstudy(m,"u",options(order=1)));
}
record uniform=stretch_cell(base,1000);
record sol=stretch_cell(base,5000);
matrix x=reshape(linspace(-2.1,2.1,51),51,1);
matrix pts=[x,zeros(51,1),zeros(51,1)];
matrix u=mpprobe(sol,pts);
matrix reference=mpprobe(uniform,pts);
matrix support=mpforce(sol,"anchor");
assert(sol.converged==1 && sol.strain_energy>0 && sol.strain_energy<uniform.strain_energy);
assert(abs(support(1)+sol.applied_force(1))<1e-5);
display("Strain energies (J), uniform and stiff core",uniform.strain_energy,sol.strain_energy);
display("Anchor reaction and applied force (N)",support,sol.applied_force);

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="strain_xx",clip="below",plane="xy",position=0.0,
    deformation_scale=20,show_original=false));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
zlabel("z (m)");
figcamera(1,1,options(azimuth=10,elevation=64));
title("Axial strain, 20x motion");
subplot(1,2,2);
plot(x,1000*reference(:,1));
hold("on");
plot(x,1000*u(:,1));
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Uniform","Stiff core",options(position=[0.35,0.83],columns=2,font_size=10));
xlabel("Position along process (m)");
ylabel("Axial motion (mm)");
title("Effect of a stiffer nucleus");
