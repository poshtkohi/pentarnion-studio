% Plane strain. Side rollers prevent lateral expansion. The lower face
% stays at y=0 and the upper face moves down by a prescribed distance.
record grid=cadmesh(cadrectangle(0,0,1,1),0.35);
record m=mpcomponent(mpmodel("Confined compression"),"sample",grid);
m=mpselect(m,"body","region");
m=mpselect(m,"left","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"right","boundary",options(box=[1,0,0,1,1,0]));
m=mpselect(m,"base","boundary",options(box=[0,0,0,1,0,0]));
m=mpselect(m,"top","boundary",options(box=[0,1,0,1,1,0]));
m=mpmaterial(m,"rubber","body",options(shear_modulus=5e5,bulk_modulus=1e6));
m=mpphysics(m,"solid_mechanics","u",options(mode="plane_strain",material_model="neo_hookean"));
m=mpboundary(m,"u","left","roller",options(axis="x"));
m=mpboundary(m,"u","right","roller",options(axis="x"));
m=mpboundary(m,"u","base","roller",options(axis="y"));
record sides=m;
m=mpboundary(m,"u","top","displacement",options(axis="y",value=-0.1,unit="m"));
record sol=mpsolve(mpstudy(m,"u",options(order=2,load_steps=5)));

% Differentiate the same energy entered explicitly as an invariant formula.
record custom=mpenergy(m,"u","mu/2*(I1bar-3)+K/2*(J-1)^2");
record other=mpsolve(mpstudy(custom,"u",options(order=2,load_steps=5)));
matrix force=mpforce(sol,"top");
matrix force_custom=mpforce(other,"top");

% The stretch s=0.9 gives F=diag(1,s,1). Differentiate W with respect
% to s for the nominal stress, then multiply by the initial area of 1 m^2.
real stretch=0.9;
real exact=5e5*stretch^(-2/3)*(stretch-(stretch^2+2)/(3*stretch))+1e6*(stretch-1);
assert(abs(force(2)/exact-1)<1e-5 && abs(force_custom(2)/exact-1)<1e-5);
matrix ratio_error=max(abs(sol.volume_ratio-stretch));
assert(ratio_error(1)<1e-6 && abs(other.strain_energy/sol.strain_energy-1)<1e-6);
display("Top force (N), built-in, formula and analytical",force(2),force_custom(2),exact);
display("Energy (J) and load increments",sol.strain_energy,sol.steps);

% Compare actual top reactions with the small-strain prediction.
% For confined compression the initial slope is K+4*mu/3.
matrix reduction=reshape(linspace(0,0.1,11),11,1);
matrix loads=zeros(11,1);
for (step=2:10) {
    record sample=mpboundary(sides,"u","top","displacement",
        options(axis="y",value=-reduction(step),unit="m"));
    record state=mpsolve(mpstudy(sample,"u",options(order=2,load_steps=2)));
    matrix top_force=mpforce(state,"top");
    loads(step)=-top_force(2);
}
loads(11)=-force(2);
matrix tangent=(1e6+4*5e5/3)*reduction;
assert(loads(end)>tangent(end));

figure(1);
clf();
subplot(1,2,1);
mpplot(sol,options(quantity="displacement_y",deformation_scale=1,show_original=false));
axis("equal");
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Vertical displacement (m)");
subplot(1,2,2);
plot(100*reduction,loads/1000);
hold("on");
plot(100*reduction,tangent/1000);
hold("off");
plotstyle(options(context_visible=false,line_width=2));
legend("Nonlinear","Initial slope",options(position=[0.27,0.80],columns=1,font_size=10));
xlabel("Height reduction (%)");
ylabel("Compressive force (kN)");
title("Force during compression");
