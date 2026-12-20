% A quaternion starts at j on the left and zero on the right.
% In both regions it rotates by LEFT multiplication with n=(i+j+k)/sqrt(3).
% The same permeability acts independently on the four coordinates.
record shape=cadfragment(cadrectangle(0,0,2,1),cadrectangle(0,0,1,1));
record grid=cadmesh(shape,0.2);
record m=mpcomponent(mpmodel("Quaternion exchange"),"strip",grid);
m=mpselect(m,"left","region",options(box=[0,0,0,1,1,0]));
m=mpselect(m,"right","region",options(box=[1,0,0,2,1,0]));
m=mpselect(m,"joint","interface");
m=mpmaterial(m,"first","left");
m=mpmaterial(m,"second","right");
m=mpparameter(m,"omega",1/sqrt(3),"1/s");
m=mpparameter(m,"perm",0.5,"m/s");
m=mpfield(m,"q","equation",options(selection="left",type="algebra",algebra="H",
    width=4,unit="1",source_unit="1/s",initial=[0,0,1,0],capacity=1,capacity_unit="1"));
m=mpfield(m,"r","equation",options(selection="right",type="algebra",algebra="H",
    width=4,unit="1",source_unit="1/s",initial=[0,0,0,0],capacity=1,capacity_unit="1"));

% The order is 1, i, j, k. Write the Hamilton product n*q explicitly.
% In particular, n*j has a negative i component and a positive k component.
m=mpequation(m,"q",options(coordinate=1,diffusion="0.25",source="-omega*(q_2+q_3+q_4)"));
m=mpequation(m,"q",options(coordinate=2,diffusion="0.25",source="omega*(q_1-q_3+q_4)"));
m=mpequation(m,"q",options(coordinate=3,diffusion="0.25",source="omega*(q_1+q_2-q_4)"));
m=mpequation(m,"q",options(coordinate=4,diffusion="0.25",source="omega*(q_1-q_2+q_3)"));
m=mpequation(m,"r",options(coordinate=1,diffusion="0.25",source="-omega*(r_2+r_3+r_4)"));
m=mpequation(m,"r",options(coordinate=2,diffusion="0.25",source="omega*(r_1-r_3+r_4)"));
m=mpequation(m,"r",options(coordinate=3,diffusion="0.25",source="omega*(r_1+r_2-r_4)"));
m=mpequation(m,"r",options(coordinate=4,diffusion="0.25",source="omega*(r_1-r_2+r_3)"));

% A positive coordinate flux leaves q and enters r.
m=mptransfer(m,"joint","q","r","perm*(q_1-r_1)","m/s",options(coordinate=1));
m=mptransfer(m,"joint","q","r","perm*(q_2-r_2)","m/s",options(coordinate=2));
m=mptransfer(m,"joint","q","r","perm*(q_3-r_3)","m/s",options(coordinate=3));
m=mptransfer(m,"joint","q","r","perm*(q_4-r_4)","m/s",options(coordinate=4));
record left=mpsolve(mpstudy(m,"q,r",options(type="transient",method="bdf2",
    end_time=1,step=0.025,save_every=2,tolerance=1e-9)));
record right=mpresult(left,"r");
assert(left.width==4 && right.width==4 && size(right.stored,2)==4);

% Interface terms cancel from the spatial integral M. Thus M'=n*M,
% M(0)=j and M(t)=(cos(t)+n*sin(t))*j.
matrix combined=left.stored+right.stored;
% Evaluate the reference with Studio's built-in Hamilton product, independently
% of the coordinate source laws. coeff uses the scalar index 0.
algebra H=builtin_algebra("quaternion");
element<H> n=(H.i+H.j+H.k)/sqrt(3);
matrix times=left.times;
matrix exact=zeros(numel(times),4);
for(frame=1:numel(times)) {
    real t=times(frame);
    element<H> orbit=(cos(t)+n*sin(t))*H.j;
    for(col=1:4) {
        exact(frame,col)=coeff(orbit,col-1);
    }
}
matrix error_max=max(max(abs(combined-exact)));
matrix mismatch=max(max(abs(left.exchange+right.exchange)));
matrix received=right.stored;
assert(error_max(1)<0.002 && mismatch(1)<1e-8);
assert(received(end,2)<0 && received(end,3)>0 && received(end,4)>0);
display("Final integrated coordinates",combined(end,:));
display("Maximum orbit error and interface mismatch",error_max(1),mismatch(1));

figure(1);
clf();
subplot(1,2,1);
mpplot(right,options(coordinate=3));
axis([1,2,0,1]);
plotstyle(options(context_visible=false,legend_visible=false));
xlabel("x (m)");
ylabel("y (m)");
title("Right region, j coordinate at 1 s");
subplot(1,2,2);
plotstyle(options(context_visible=false,line_width=2));
plot(left.times,combined(:,2));
hold("on");
plot(left.times,combined(:,3));
plot(left.times,combined(:,4));
hold("off");
legend("i","j","k",options(position=[0.32,0.68],columns=3,font_size=10));
xlabel("Time (s)");
ylabel("Integral (m^3)");
title("Integrated imaginary coordinates");
