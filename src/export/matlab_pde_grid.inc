R"PENTA_PDE2_M(
function result=penta_grid_slice(field,row,varargin)
if field.dimension~=2 || row~=fix(row) || row<1 || row>numel(field.t)
    error('pdeslice requires a two-dimensional field and a one-based time index');
end
if isempty(varargin),values=field.values;else,values=pentapde('pdecoeff',field,varargin{1});end
result=reshape(values(row,:),field.nx,field.ny).';
end

function [coordinates,spacing]=penta_grid_axis(axis,lengthValue,periodic)
coordinates=axis(:);
n=numel(axis);
if ~isvector(axis)||n<3||n>256||~isreal(axis)||any(~isfinite(coordinates))
    error('PDE grid axes require 3..256 finite real coordinates');
end
spacing=coordinates(2)-coordinates(1);
expected=spacing*(n-1+double(periodic));
if spacing<=0||~isfinite(expected)||any(abs(diff(coordinates)-spacing)>1e-9*spacing)||...
        (~isempty(lengthValue)&&(~isfinite(lengthValue)||abs(lengthValue-expected)>1e-9*expected))
    error('PDE grid lengths must match increasing uniform axes, omitting periodic duplicate endpoints');
end
end

function operator=penta_grid_laplacian(n,scale,periodic)
operator=spdiags(repmat([-scale,2*scale,-scale],n,1),[-1,0,1],n,n);
if periodic
    operator(1,end)=-scale;operator(end,1)=-scale;
else
    operator(1,2)=-2*scale;operator(end,end-1)=-2*scale;
end
end

function out=penta_grid_solve(fn,x,y,initial,options,names,kinds)
checkoptions(options,{'parameters','integrator','boundary','length_x','length_y','diffusion',...
    'diffusion_x','diffusion_y','t0','t1','time_step','sample_step','boundary_value',...
    'max_steps','max_reaction_evaluations','max_wall_seconds','threads'});
boundary=opt(options,'boundary','periodic');
integrator=opt(options,'integrator','rk4');
if ~any(strcmp(boundary,{'periodic','dirichlet','neumann'}))||~any(strcmp(integrator,{'rk4','imex_euler'}))
    error('Unsupported structured PDE target boundary or integrator');
end
periodic=strcmp(boundary,'periodic');fixed=strcmp(boundary,'dirichlet');
if ~fixed&&isfield(options,'boundary_value'),error('boundary_value requires Dirichlet boundaries');end
[x,dx]=penta_grid_axis(x,opt(options,'length_x',[]),periodic);
[y,dy]=penta_grid_axis(y,opt(options,'length_y',[]),periodic);
nx=numel(x);ny=numel(y);nodes=nx*ny;components=1+4*strcmp(kinds{1},'pentarnion');
if nodes>16384||~isequal(size(initial),[ny,nx]),error('PDE initial field must be ny-by-nx with at most 16384 nodes');end
state=reshape(penta_runtime('pack',{initial}),components,nodes).';
if ~isreal(state)||any(~isfinite(state(:))),error('Nonfinite or complex PDE initial field');end
diffusionX=opt(options,'diffusion_x',opt(options,'diffusion',.1));
diffusionY=opt(options,'diffusion_y',opt(options,'diffusion',.1));
sx=diffusionX/dx^2;sy=diffusionY/dy^2;
start=opt(options,'t0',0);ending=opt(options,'t1',1);
step=opt(options,'time_step',.001);sample=opt(options,'sample_step',.05);
seconds=opt(options,'max_wall_seconds',120);
if any(~isfinite([sx,sy,start,ending,step,sample,seconds]))||min(sx,sy)<0||ending<start||...
        step<=0||sample<=0||seconds<=0||seconds>3600
    error('Invalid structured PDE target settings');
end
if strcmp(integrator,'rk4')&&step*(sx+sy)>.60,error('Explicit PDE2 RK4 diffusion bound exceeded');end
capacity=ceil((ending-start)/sample)+2;
if capacity*nodes>1000000,error('PDE2 retained fields exceed one million entries');end
maximum=opt(options,'max_steps',1000000);maxcalls=opt(options,'max_reaction_evaluations',20000000);
requested=opt(options,'threads',0);
resources=[maximum,maxcalls,requested];
if any(~isfinite(resources))||any(resources~=fix(resources))||any(resources<[1,1,0])||any(resources>[10000000,1000000000,64])
    error('Invalid PDE2 resource limits');
end
bindings=opt(options,'parameters',struct);bound=names(5:end);
if ~isequal(sort(fieldnames(bindings)),sort(bound(:))),error('Bind every trailing PDE2 parameter');end
parameters=cell(size(bound));
for j=1:numel(bound),parameters{j}=penta_runtime('cast',bindings.(bound{j}),kinds{j+4});end
stiffness=kron(speye(ny),penta_grid_laplacian(nx,sx,periodic))...
         +kron(penta_grid_laplacian(ny,sy,periodic),speye(nx));
identity=speye(nodes);
weights=ones(nx,ny);freeGrid=true(nx,ny);
if ~periodic
    weights([1,end],:)=weights([1,end],:)*.5;
    weights(:,[1,end])=weights(:,[1,end])*.5;
end
if fixed,freeGrid([1,end],:)=false;freeGrid(:,[1,end])=false;end
weights=weights(:)/sum(weights(:));free=freeGrid(:);
boundaryValue=zeros(nodes,components);
if fixed
    boundaryValue(~free,:)=repmat(penta_runtime('pack',{penta_runtime('cast',opt(options,'boundary_value',0),kinds{1})}).',nnz(~free),1);
    state(~free,:)=boundaryValue(~free,:);
end
times=zeros(capacity,1);values=zeros(capacity,nodes,components);
means=zeros(capacity,components);rms=zeros(capacity,1);
count=0;steps=0;calls=0;solves=0;factorizations=0;lastStep=nan;
sampleIndex=1;t=start;clock=tic;saveSample;
while t<ending
    if steps>=maximum||toc(clock)>seconds,error('PDE2 target step or wall-time budget exceeded');end
    target=min(ending,start+sampleIndex*sample);
    if target<=t,sampleIndex=sampleIndex+1;continue;end
    dt=min(step,target-t);
    if t+dt<=t,error('PDE2 step cannot advance binary64 time');end
    if strcmp(integrator,'rk4')
        k1=rhs(t,state);k2=rhs(t+dt/2,state+dt*k1/2);
        k3=rhs(t+dt/2,state+dt*k2/2);k4=rhs(t+dt,state+dt*k3);
        state=state+(dt/6)*(k1+2*k2+2*k3+k4);
    else
        force=reaction(t,state);
        if dt~=lastStep
            operator=identity+dt*stiffness;
            factor=decomposition(operator(free,free),'lu');
            correction=operator*boundaryValue;lastStep=dt;factorizations=factorizations+1;
        end
        load=state+dt*force-correction;
        state(free,:)=factor\load(free,:);solves=solves+components;
    end
    if any(~isfinite(state(:))),error('PDE2 field escaped finite target range');end
    t=t+dt;steps=steps+1;
    if t>=target-16*eps*max(1,abs(target)),t=target;saveSample;sampleIndex=sampleIndex+1;end
end
out=struct('x',x.','y',y.','t',times(1:count),'values',0,'mean',0,'spatial_rms',rms(1:count),...
    'dimension',2,'nx',nx,'ny',ny,'steps',steps,'reaction_evaluations',calls,'native_operations',0,...
    'status','completed','message','Portable structured finite differences','method','fd',...
    'integrator',integrator,'boundary',boundary,'diffusion_x',diffusionX,'diffusion_y',diffusionY,...
    'elapsed_seconds',toc(clock),'cache_hit',0,'cache_key','','linear_solves',solves,...
    'factorizations',factorizations,'threads_requested',requested,'threads_granted',1,...
    'threads_used',1,'peak_active_threads',1,'parallel_calls',0);
if components==1
    out.values=values(1:count,:,1);out.mean=means(1:count,:);
else
    out.values=cell(count,nodes);out.mean=cell(count,1);
    for row=1:count
        out.mean{row}=struct('c',means(row,:));
        for column=1:nodes,out.values{row,column}=struct('c',reshape(values(row,column,:),1,components));end
    end
end
    function value=reaction(when,current)
        if toc(clock)>seconds||calls+nodes>maxcalls,error('PDE2 target reaction or wall-time budget exceeded');end
        value=zeros(size(current));
        for index=1:nodes
            u=current(index,1);
            if components==5,u=struct('c',current(index,:));end
            value(index,:)=penta_runtime('pack',{fn(u,when,x(mod(index-1,nx)+1),y(floor((index-1)/nx)+1),parameters{:})}).';
        end
        calls=calls+nodes;
        if any(~isfinite(value(:))),error('Nonfinite exported PDE2 reaction');end
    end
    function value=rhs(when,current)
        value=reaction(when,current)-stiffness*current;value(~free,:)=0;
    end
    function saveSample
        count=count+1;average=weights.'*state;times(count)=t;
        values(count,:,:)=reshape(state,1,nodes,components);means(count,:)=average;
        rms(count)=sqrt(weights.'*sum((state-average).^2,2));
    end
end
)PENTA_PDE2_M"
