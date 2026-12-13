R"PENTA_SOLVER_M(function out = penta_explicit_ode(operation,varargin)
switch operation
    case 'solve', out = solve_explicit(varargin{:});
    case 'query', out = query_explicit(varargin{:});
    otherwise, error('Unknown explicit ODE adapter operation');
end
end

function out = solve_explicit(model,names,widths,builders,initial,parameters,settings)
t0 = option(settings,'t0',0); t1 = option(settings,'t1',10);
y0 = coordinates(initial);
if ~isscalar(t0) || ~isscalar(t1) || ~all(isfinite([t0,t1,y0.'])) || numel(y0) ~= sum(widths)
    error('Explicit ODE needs finite time bounds and its complete initial coordinate vector');
end
orientation = sign(t1-t0); if orientation == 0, orientation = 1; end
if isfield(settings,'output_times')
    times = settings.output_times(:);
else
    step = option(settings,'sample_step',.01);
    if ~isscalar(step) || ~isfinite(step) || step <= 0 || abs(t1-t0)/step >= 1000000
        error('Invalid or excessive explicit ODE sampling grid');
    end
    offsets = (0:ceil(abs(t1-t0)/step)-1)*step;
    times = [t0+orientation*offsets(offsets < abs(t1-t0)),t1].';
end
if isempty(times) || numel(times)>1000000 || numel(times)*numel(y0)>8000000 || ...
        any(~isfinite(times)) || any(orientation*diff(times)<=0) || ...
        any(orientation*(times-t0)<0) || any(orientation*(times-t1)>0)
    error('Requested ODE output times must be ordered and inside the declared interval');
end
boundaries = [0,cumsum(widths)]; calls = 0; eventCalls = 0; started = tic;
maximum = option(settings,'max_evaluations',1000000); limit = option(settings,'max_seconds',120);
if ~isscalar(maximum) || ~isscalar(limit) || ~isfinite(maximum) || maximum~=fix(maximum) || ...
        maximum<1 || ~isfinite(limit) || limit<=0
    error('Invalid explicit ODE work limit');
end
options = odeset;
relative = option(settings,'rtol',1e-6); absolute = option(settings,'atol',1e-8);
if ~isscalar(relative) || ~isscalar(absolute) || ~all(isfinite([relative,absolute])) || min(relative,absolute)<=0
    error('Explicit ODE tolerances must be positive and finite');
end
options = odeset(options,'RelTol',relative,'AbsTol',absolute);
for name = {'initial_step','max_step'}
    step = option(settings,name{1},0);
    if ~isscalar(step) || ~isfinite(step) || step<0, error('Invalid explicit ODE time step'); end
    if step>0 && t0~=t1
        if strcmp(name{1},'initial_step'), key = 'InitialStep'; else, key = 'MaxStep'; end
        options = odeset(options,key,min(step,abs(t1-t0)));
    end
end
eventCount = 0; terminal = []; eventDirection = [];
if isfield(settings,'events')
    eventCount = numel(event_values(t0,y0));
    if eventCount<1 || eventCount>64, error('Explicit ODE needs between one and 64 event values'); end
    terminal = event_option('event_terminal',[0 1]);
    eventDirection = event_option('event_direction',[-1 0 1]);
    options = odeset(options,'Events',@events);
end
sol = []; actual = t1;
eventTimes = zeros(0,1); eventIndices = zeros(0,1); eventSamples = zeros(0,numel(y0));
directions = zeros(0,1); stopped = false;
if t0 ~= t1
    sol = ode45(@rhs,[t0,t1],y0,options);
    actual = sol.x(end);
    times = times(orientation*(times-actual)<=0);
    if isfield(sol,'ie') && ~isempty(sol.ie)
        eventTimes = sol.xe(:); eventIndices = sol.ie(:); eventSamples = sol.ye.';
        stopped = any(eventTimes==actual & terminal(eventIndices)>0);
        step = sqrt(eps)*max([1,abs(t0),abs(actual)]); directions = zeros(size(eventTimes));
        for k = 1:numel(eventTimes)
            before = max(min(t0,actual),eventTimes(k)-step);
            after = min(max(t0,actual),eventTimes(k)+step);
            a = event_values(before,deval(sol,before)); b = event_values(after,deval(sol,after));
            directions(k) = sign(b(eventIndices(k))-a(eventIndices(k)));
        end
    end
    if orientation*(actual-t1)<0 && ~stopped
        error('Explicit ODE solver stopped before the declared final time');
    end
    if stopped && (isempty(times) || times(end)~=actual), times(end+1,1) = actual; end
    values = deval(sol,times).';
else
    values = y0.';
end
out = struct('t',times);
for k = 1:numel(names)
    out.(names{k}) = series(values(:,boundaries(k)+1:boundaries(k+1)),builders{k});
end
out.penta_explicit = struct('sol',sol,'initial',y0,'start',t0,'last',actual,...
    'names',{names},'boundaries',boundaries,'builders',{builders},'calls',calls,...
    'eventCalls',eventCalls,'elapsed',toc(started),'eventTimes',eventTimes,...
    'eventIndices',eventIndices,'samples',eventSamples,'directions',directions,'stopped',stopped);

    function dy = rhs(t,y)
        calls = calls+1;
        if calls>maximum || toc(started)>limit, error('Explicit ODE exceeded its work allowance'); end
        dy = coordinates(model(t,y,parameters));
        if numel(dy)~=numel(y) || any(~isfinite(dy))
            error('Explicit ODE callback must return its complete finite coordinate vector');
        end
    end

    function value = event_values(t,y)
        eventCalls = eventCalls+1;
        groups = cell(1,numel(widths));
        for j = 1:numel(widths)
            row = y(boundaries(j)+1:boundaries(j+1)).';
            if isempty(builders{j}), groups{j} = row(1); else, groups{j} = builders{j}(row); end
        end
        value = coordinates(settings.events(t,groups{:},parameters{:}));
        if any(~isfinite(value)), error('Explicit ODE event values must be finite'); end
    end

    function values = event_option(name,legal)
        values = option(settings,name,0); values = values(:);
        if isscalar(values), values = repmat(values,eventCount,1); end
        if numel(values)~=eventCount || any(~ismember(values,legal)), error('Invalid explicit ODE event option %s',name); end
    end

    function [value,stop,dir] = events(t,y)
        value = event_values(t,y);
        if numel(value)~=eventCount, error('Explicit ODE callback changed its event count'); end
        stop = terminal; dir = eventDirection;
    end
end

function out = query_explicit(name,solution,varargin)
if ~isstruct(solution) || ~isfield(solution,'penta_explicit')
    out = penta_runtime('ode_query',name,solution,varargin{:}); return
end
meta = solution.penta_explicit;
switch name
    case 'odeevents'
        out = struct('t',meta.eventTimes,'y',meta.samples,'index',meta.eventIndices,...
                     'direction',meta.directions,'terminal',double(meta.stopped));
    case 'odestats'
        steps = 0; last = 0;
        if ~isempty(meta.sol)
            steps = numel(meta.sol.x)-1;
            if steps, last = meta.sol.x(end)-meta.sol.x(end-1); end
        end
        out = struct('method','matlab_ode45','jacobian','none','steps',steps,...
            'rhs_evaluations',meta.calls,'jacobian_evaluations',0,'event_evaluations',meta.eventCalls,...
            'sensitivity_rhs_evaluations',0,'error_test_failures',-1,'nonlinear_iterations',-1,...
            'last_step',last,'last_order',-1,'elapsed_seconds',meta.elapsed,'cache_hit',0,'cache_key','',...
            'terminal_event',double(meta.stopped),'dense_segments',steps,'sensitivity_count',0,...
            'sensitivity_parameters',0,'sensitivity_initial',0);
    case 'deval'
        query = varargin{1}; state = '';
        if numel(varargin)>1, state = varargin{2}; elseif numel(meta.names)==1, state = meta.names{1}; end
        index = find(strcmp(meta.names,state),1); low = min(meta.start,meta.last); high = max(meta.start,meta.last);
        if isempty(index) || any(~isfinite(query(:)) | query(:)<low | query(:)>high)
            error('Invalid explicit ODE dense query');
        end
        if isempty(meta.sol), values = repmat(meta.initial.',numel(query),1);
        else, values = deval(meta.sol,query(:)).'; end
        out = reshape(series(values(:,meta.boundaries(index)+1:meta.boundaries(index+1)),meta.builders{index}),size(query));
    otherwise, error('Explicit ODE exports do not integrate sensitivities');
end
end

function value = option(settings,name,fallback)
if isfield(settings,name), value = settings.(name); else, value = fallback; end
end

function out = coordinates(value)
if iscell(value)
    cells = cellfun(@coordinates,value(:),'UniformOutput',false); out = vertcat(cells{:});
elseif isstruct(value) && isfield(value,'c')
    out = value.c(:);
else
    out = value(:);
end
end

function out = series(values,builder)
if isempty(builder), out = values(:,1); return, end
out = cell(size(values,1),1);
for k = 1:size(values,1), out{k} = builder(values(k,:)); end
end
)PENTA_SOLVER_M"
