R"PENTA_FLUX_M(
function value=penta_flux_vector(value,label,minimum)
if ~isnumeric(value)||~isreal(value)||~isvector(value)||numel(value)<minimum||any(~isfinite(value(:)))
    error('%s must be a finite real vector',label);
end
value=double(value(:));
end

function [faces,centres,width]=penta_flux_grid(value)
faces=penta_flux_vector(value,'Periodic cell faces',3);
width=(faces(end)-faces(1))/(numel(faces)-1);
intervals=diff(faces);
tolerance=min(width/200,8*eps*max([abs(faces(1)),abs(faces(end)),width]));
if numel(faces)>1000001||~isfinite(width)||width<=0||any(intervals<=0)||any(abs(intervals-width)>tolerance)
    error('Periodic cell faces must be strictly increasing and uniformly spaced');
end
centres=faces(1:end-1)+intervals/2;
end

function valid=penta_flux_type_matches(value,kind)
switch kind
case 'real'
    valid=isnumeric(value)&&isreal(value)&&isscalar(value)&&isfinite(value);
case 'pentarnion'
    valid=isstruct(value)&&isfield(value,'c')&&~isfield(value,'table')&&numel(value.c)==5;
case 'quaternion'
    valid=isstruct(value)&&isfield(value,'c')&&~isfield(value,'table')&&numel(value.c)==4;
otherwise
    valid=startsWith(kind,'table:')&&penta_is_table(value)&&strcmp(value.table.key,kind(7:end));
end
end

function state=penta_flux_initial(initial,metadata,nx,ny,planar)
names=metadata.names;
if isstruct(initial)
    if ~isequal(sort(fieldnames(initial)),sort(names(:)))
        error('Supply exactly one named initial field per conserved field');
    end
    arrays=cell(size(names));
    for k=1:numel(names),arrays{k}=initial.(names{k});end
elseif iscell(initial)&&numel(initial)==numel(names)&&...
        (numel(names)~=1||iscell(initial{1})||isnumeric(initial{1}))
    arrays=initial;
else
    arrays={initial};
end
if numel(arrays)~=numel(names)
    error('Supply exactly one initial array per conserved field');
end
state=zeros(nx,ny,sum(metadata.widths));
offset=0;
for k=1:numel(names)
    array=arrays{k};kind=metadata.kinds{k};width=metadata.widths(k);
    if planar
        shapeOK=isequal(size(array),[ny,nx]);
    else
        shapeOK=isvector(array)&&numel(array)==nx;
    end
    if ~shapeOK,error('Initial field dimensions must match the periodic grid');end
    if strcmp(kind,'real')
        data=penta_flux_vector(reshape(array.',[],1),'Initial cell values',nx*ny);
    else
        if ~iscell(array)||~all(cellfun(@(item) penta_flux_type_matches(item,kind),array(:)))
            error('Initial field does not preserve its declared algebra');
        end
        entries=reshape(array.',1,[]);
        data=zeros(nx*ny,width);
        for n=1:numel(entries),data(n,:)=entries{n}.c(:).';end
    end
    state(:,:,offset+(1:width))=reshape(data,nx,ny,width);
    offset=offset+width;
end
if any(~isfinite(state(:))),error('Initial field coefficients must be finite');end
end

function parameters=penta_flux_bind(settings,metadata)
provided=opt(settings,'parameters',struct);
if ~isstruct(provided)||~all(ismember(fieldnames(provided),metadata.parameter_names))
    error('Unknown fixed flux parameter');
end
parameters=cell(size(metadata.parameter_names));
for k=1:numel(parameters)
    name=metadata.parameter_names{k};
    kind=metadata.parameter_kinds{k};
    if isfield(provided,name)
        value=provided.(name);
    elseif metadata.has_default(k)
        value=metadata.defaults{k};
    else
        error('Missing fixed flux parameter %s',name);
    end
    value=penta_runtime('cast',value,kind);
    if ~penta_flux_type_matches(value,kind)||any(~isfinite(penta_runtime('pack',{value})))
        error('Invalid fixed flux parameter %s',name);
    end
    parameters{k}=value;
end
end

function value=penta_flux_group(kind,row)
switch kind
case 'real',value=row(1);
case 'pentarnion',value=struct('c',row);
case 'quaternion',value=penta_runtime('quaternion',row);
otherwise,value=penta_table_element(kind(7:end),row);
end
end

function out=penta_flux(callback,batch,xFaces,yFaces,initial,settings,metadata)
% Conservative periodic finite volumes on a line or rectangle.
checkoptions(settings,{'times','speed','cfl','order','parameters','max_steps','max_work','max_seconds'});
if ~isfield(settings,'times')||~isfield(settings,'speed')
    error('Conservative PDE settings require times and speed');
end
[xFaces,x,dx]=penta_flux_grid(xFaces);
planar=~isempty(yFaces);
if planar,[yFaces,y,dy]=penta_flux_grid(yFaces);else,y=0;dy=1;end
nx=numel(x);ny=numel(y);cells=nx*ny;width=sum(metadata.widths);
times=penta_flux_vector(settings.times,'Requested sample times',1);
order=opt(settings,'order',2);speed=settings.speed;cfl=opt(settings,'cfl',.4);
maximumSeconds=opt(settings,'max_seconds',120);
maximumSteps=opt(settings,'max_steps',100000);
defaultWork=1000000000;if planar,defaultWork=100000000000;end
maximumWork=opt(settings,'max_work',defaultWork);
if any(diff(times)<=0)||~isscalar(order)||~any(order==[1,2])||~isscalar(speed)||...
        ~isscalar(cfl)||~isscalar(maximumSeconds)||any(~isreal([speed,cfl,maximumSeconds]))||...
        any(~isfinite([speed,cfl,maximumSeconds]))||speed<0||cfl<=0||cfl>(1/order)||maximumSeconds<=0
    error('Invalid conservative PDE speed, CFL, wall limit or sample ordering');
end
if ~isscalar(maximumSteps)||~isscalar(maximumWork)||~isreal([maximumSteps,maximumWork])||...
        any(~isfinite([maximumSteps,maximumWork]))||maximumSteps~=fix(maximumSteps)||...
        maximumWork~=fix(maximumWork)||maximumSteps<1||maximumWork<1||...
        maximumSteps>1000000||maximumWork>1000000000000
    error('Invalid conservative PDE step or coordinate-work limit');
end
nt=numel(times);
if cells>1000000||nt*cells*width>8000000||any(nt*cells*metadata.widths>1000000)||...
        any(nx*metadata.widths>100000)||nt*ny>100000
    error('Retained conservative PDE field exceeds its storage bound');
end
state=penta_flux_initial(initial,metadata,nx,ny,planar);
parameters=penta_flux_bind(settings,metadata);
offsets=[0,cumsum(metadata.widths)];
rate=speed/dx;if planar,rate=rate+speed/dy;end
if ~isfinite(rate),error('Multidimensional CFL rate overflowed');end
maximumStep=inf;if rate,maximumStep=cfl/rate;end
area=dx*dy;
if ~isfinite(area)||area<=0,error('Conservative PDE grid cell area is outside the real range');end
[gridX,gridY]=ndgrid(xFaces(1:end-1),y);
coordinates={{gridX(:),gridY(:)}};
if planar
    [gridX,gridY]=ndgrid(x,yFaces(1:end-1));
    coordinates{2}={gridX(:),gridY(:)};
end
spacing=[dx,dy];
work=0;steps=0;count=0;minStep=0;maxStep=0;maxCfl=0;wall=tic;
charge(3*numel(state));
initialSum=sum(reshape(state,[],width),1);
initialAbsolute=sum(abs(reshape(state,[],width)),1)*area;
if any(~isfinite(initialAbsolute))||any(~isfinite(initialSum))
    error('Initial conservative PDE integral overflowed');
end
drift=zeros(1,width);
samples=zeros(nx,ny,width,nt);
samples(:,:,:,1)=state;
current=times(1);
for sample=2:nt
    target=times(sample);
    while current<target
        if steps==maximumSteps,error('Conservative PDE step limit exceeded');end
        remain=target-current;
        tolerance=min(maximumStep*1e-12,32*eps*max(abs(current),abs(target)));
        if remain<=maximumStep||remain-maximumStep<=tolerance
            finish=target;
        else
            finish=current+maximumStep;
            if finish-current>maximumStep
                finish=penta_flux_previous_float(finish);
            end
        end
        if finish<=current,error('CFL step cannot advance binary64 time');end
        step=finish-current;
        if ~isfinite(step),error('Conservative PDE time step overflowed');end
        updated=advance(state,current,step);
        if order==2,updated=state/2+advance(updated,finish,step)/2;end
        if any(~isfinite(updated(:))),error('Conservative PDE update overflowed');end
        state=updated;current=finish;
        if steps==0,minStep=step;else,minStep=min(minStep,step);end
        maxStep=max(maxStep,step);maxCfl=max(maxCfl,step*rate);steps=steps+1;
        charge(numel(state));
        drift=max(drift,abs(sum(reshape(state,[],width),1)-initialSum)*area);
    end
    charge(numel(state));
    samples(:,:,:,sample)=state;
end
charge(0);
if any(~isfinite(drift)),error('Conservative PDE integral drift overflowed');end
layout='node_coefficients';format='PDEFlux-v1';solver='forward_euler';
if planar,layout='sample_y_rows_x_coordinates';format='PDEFlux2-v1';end
if order==2,solver='ssprk2';end
fields=struct;
for k=1:numel(metadata.names)
    indices=offsets(k)+1:offsets(k+1);gamma=0;
    if strcmp(metadata.kinds{k},'pentarnion'),gamma=penta_runtime('gamma');end
    coefficients=reshape(permute(samples(:,:,indices,:),[2,4,3,1]),ny*nt,nx*numel(indices));
    fields.(metadata.names{k})=struct('coefficients',coefficients,'initial_integral',initialSum(indices)*area,...
        'initial_integral_absolute',initialAbsolute(indices),'conservation_drift',drift(indices),...
        'components',numel(indices),'algebra_id',metadata.ids{k},'algebra_hash',metadata.hashes{k},...
        'basis_labels',metadata.bases{k},'gamma',gamma,'value_layout',layout);
end
out=struct('format',format,'status','completed','method','rusanov_finite_volume','boundary','periodic',...
    'integrator',solver,'dimension',1+planar,'nodes',cells,'order',order,'x',x.','t',times,'dx',dx,...
    'steps',steps,'flux_evaluations',count,'native_work',0,'target_work',work,...
    'speed',speed,'min_dt',minStep,'max_dt',maxStep,'max_cfl',maxCfl,'fields',fields);
if planar
    out.y=y.';out.x_faces=xFaces.';out.y_faces=yFaces.';out.nx=nx;out.ny=ny;out.dy=dy;
else
    out.faces=xFaces.';
end

    function charge(amount)
        if toc(wall)>maximumSeconds,error('Conservative PDE wall-time limit exceeded');end
        if work+amount>maximumWork,error('Conservative PDE coordinate-work limit exceeded');end
        work=work+amount;
    end

    function result=evaluate(when,faceX,faceY,normalX,normalY,laneValues)
        count=count+size(laneValues,1);
        if isempty(laneValues),result=laneValues;return;end
        if ~isempty(batch)
            result=batch(when,faceX,faceY,normalX,normalY,laneValues,parameters);
        else
            result=zeros(size(laneValues));
            for lane=1:size(laneValues,1)
                if mod(lane,256)==1,charge(0);end
                groups=cell(size(metadata.names));
                for g=1:numel(groups)
                    groups{g}=penta_flux_group(metadata.kinds{g},laneValues(lane,offsets(g)+1:offsets(g+1)));
                end
                if planar,leading={when,faceX(lane),faceY(lane),normalX,normalY};
                else,leading={when,faceX(lane),normalX};end
                returned=callback(leading{:},groups{:},parameters{:});
                if ~iscell(returned),returned={returned};end
                if numel(returned)~=numel(groups)
                    error('Flux callback must preserve conserved field types in order');
                end
                for g=1:numel(groups)
                    if ~penta_flux_type_matches(returned{g},metadata.kinds{g})
                        error('Flux callback must preserve conserved field types in order');
                    end
                end
                result(lane,:)=penta_runtime('pack',returned).';
            end
        end
        if ~isequal(size(result),size(laneValues))||~isreal(result)||any(~isfinite(result(:)))
            error('Flux callback must return every finite real coefficient');
        end
    end

    function advanced=advance(data,when,step)
        if planar,units=9+2*(order==2);else,units=5+(order==2);end
        charge(units*numel(data));
        advanced=data;
        for direction=1:1+planar
            previous=circshift(data,1,direction);
            if order==2
                dl=data-previous;
                dr=circshift(data,-1,direction)-data;
                same=(dl>0&dr>0)|(dl<0&dr<0);
                slope=zeros(size(data));
                slope(same)=sign(dl(same)).*min(min(2*abs(dl(same)),2*abs(dr(same))),abs(dl(same)/2+dr(same)/2));
                left=previous+circshift(slope,1,direction)/2;
                right=data-slope/2;
            else
                left=previous;right=data;
            end
            left=reshape(left,cells,width);right=reshape(right,cells,width);
            if any(~isfinite(left(:)))||any(~isfinite(right(:)))
                error('Conservative PDE reconstruction overflowed');
            end
            faceX=coordinates{direction}{1};faceY=coordinates{direction}{2};
            normalX=double(direction==1);normalY=double(direction==2);
            first=evaluate(when,faceX,faceY,normalX,normalY,left);
            if planar
                % A periodic face reuses one physical flux for bit-identical states.
                changed=any(reshape(typecast(left(:),'uint64')~=typecast(right(:),'uint64'),cells,width),2);
                second=evaluate(when,faceX(changed),faceY(changed),normalX,normalY,right(changed,:));
                numerical=first;
                numerical(changed,:)=first(changed,:)/2+second/2-(speed/2)*(right(changed,:)-left(changed,:));
            else
                second=evaluate(when,faceX,faceY,normalX,normalY,right);
                numerical=first/2+second/2-(speed/2)*(right-left);
            end
            numerical=reshape(numerical,nx,ny,width);
            advanced=advanced+(step/spacing(direction))*(numerical-circshift(numerical,-1,direction));
        end
    end
end

function value=penta_flux_previous_float(value)
if value==0,value=-eps(0);return;end
bits=typecast(value,'uint64');
if value>0,bits=bits-uint64(1);else,bits=bits+uint64(1);end
value=typecast(bits,'double');
end
)PENTA_FLUX_M"
