% PCHIP interpolates monotone data without introducing overshoot.
matrix x=[0,1,2,3,4];
matrix values=[0,0.2,0.8,0.85,1];
matrix q=linspace(0,4,129);
matrix p=interp1(x,values,q,"pchip");
assert(abs(p(1))<1e-12 && abs(p(end)-1)<1e-12);
for (sample_index=2:numel(q)) {
    assert(p(sample_index)>=p(sample_index-1)-1e-12);
    assert(p(sample_index)>=-1e-12 && p(sample_index)<=1+1e-12);
}

% Linear data are reproduced by both local Akima variants on a nonuniform grid.
matrix uneven=[0,0.5,2,3,5];
matrix straight=[2,3.5,8,11,17];
matrix expected=[2.75,5,9.5,14];
matrix queries=[0.25,1,2.5,4];
assert(norm(interp1(uneven,straight,queries,"akima")-expected,"fro")<1e-12);
assert(norm(interp1(uneven,straight,queries,"makima")-expected,"fro")<1e-12);

% Select the boundary policy explicitly if a query is outside the sampled domain.
assert(interp1(x,values,-1,"linear","clamp")==0);
assert(abs(interp1([0,1],[0,2],-0.5,"linear","extrap")+1)<1e-12);
boolean rejected=false;
try {
    interp1(x,values,-1);
} catch (error cause) {
    rejected=true;
}
assert(rejected);
display("PCHIP monotonic sample count",numel(p));
