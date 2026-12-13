R"penta_flux(function result = penta_flux(flux, faces, initial, settings, names, widths, ...
        constructors, metadata, parameterNames, defaults)
% Portable 1D periodic finite-volume solver. SPDX-License-Identifier: Apache-2.0
times = real_vector(settings.times);
speed = settings.speed;
order = option(settings, 'order', 2);
cfl = option(settings, 'cfl', 0.4);
stepLimit = option(settings, 'max_steps', 100000);
seconds = option(settings, 'max_seconds', 120);
assert(ismember(order, [1 2]) && cfl > 0 && cfl <= 1/order, ...
    'pdeflux requires order 1 or 2 and a CFL at most 1 or 0.5, respectively');
assert(isfinite(speed) && speed >= 0 && isfinite(seconds) && seconds > 0 && ...
    stepLimit >= 1 && stepLimit <= 1000000 && stepLimit == fix(stepLimit), ...
    'Invalid pdeflux speed, step or time allowance');
assert(~isempty(times) && all(diff(times) > 0), 'pdeflux sample times must be finite and strictly increasing');

faces = real_vector(faces);
cells = numel(faces) - 1;
assert(cells >= 2 && cells <= 4096, 'Portable pdeflux requires 2 to 4096 cells');
dx = (faces(end) - faces(1)) / cells;
tolerance = min(dx / 200, 8 * eps * max([abs(faces(1)), abs(faces(end)), dx]));
spacing = diff(faces);
assert(isfinite(dx) && all(spacing > 0) && all(abs(spacing - dx) <= tolerance), ...
    'pdeflux requires uniformly spaced and strictly increasing faces');
width = sum(widths);
assert(numel(times) * cells * width <= 8000000, 'pdeflux retained coordinates exceed 8000000');
ends = [0, cumsum(widths)];
columns = arrayfun(@(k) ends(k)+1:ends(k+1), 1:numel(names), 'UniformOutput', false);
if isstruct(initial) && numel(initial) == 1 && all(isfield(initial, names))
    initial = cellfun(@(name) initial.(name), names, 'UniformOutput', false);
elseif numel(names) == 1
    % A checked single algebra array is a cell vector of coefficient structs.
    % A tuple of arrays has a vector as its first member.
    if ~iscell(initial) || numel(initial) ~= 1 || isstruct(initial{1})
        initial = {initial};
    end
end
assert(iscell(initial) && numel(initial) == numel(names), 'Supply one initial array per pdeflux field');
state = zeros(cells, width);
for k = 1:numel(names)
    values = initial{k};
    assert(isvector(values) && numel(values) == cells, 'pdeflux requires one initial value per cell');
    if isempty(constructors{k})
        state(:, columns{k}) = real_vector(values);
    else
        for i = 1:cells
            state(i, columns{k}) = pack(values{i}, constructors{k}, widths(k));
        end
    end
end

bindings = option(settings, 'parameters', struct());
parameters = defaults;
for k = 1:numel(parameterNames)
    parameters{k} = option(bindings, parameterNames{k}, defaults{k});
end
started = tic;
fluxEvaluations = 0;
work = numel(state) * (3 + numel(times));
initialSum = sum(state, 1);
initialIntegral = finite(initialSum * dx);
initialAbsolute = finite(sum(abs(state), 1) * dx);
drift = zeros(1, width);
samples = zeros(numel(times), cells * width);
samples(1, :) = reshape(state.', 1, []);
elapsed = times(1);
if speed == 0
    dtMaximum = inf;
else
    dtMaximum = cfl * dx / speed;
end
steps = 0;
minDt = 0;
maxDt = 0;
maxCfl = 0;
for k = 2:numel(times)
    requested = times(k);
    while elapsed < requested
        check_time();
        assert(steps < stepLimit, 'Portable pdeflux exceeded its step allowance');
        rounding = min(dtMaximum * 1e-12, 32 * eps * max(abs(requested), abs(elapsed)));
        if requested - elapsed <= dtMaximum || requested - elapsed - dtMaximum <= rounding
            nextTime = requested;
        else
            nextTime = elapsed + dtMaximum;
            if nextTime - elapsed > dtMaximum
                nextTime = preceding(nextTime);
            end
        end
        dt = nextTime - elapsed;
        assert(isfinite(dt) && dt > 0, 'The pdeflux time step cannot advance the current time');
        stage = advance(state, elapsed, dt, []);
        if order == 2
            state = advance(stage, nextTime, dt, state);
        else
            state = stage;
        end
        elapsed = nextTime;
        drift = finite(max(drift, abs(sum(state, 1) - initialSum) * dx));
        if steps == 0
            minDt = dt;
        end
        minDt = min(minDt, dt);
        maxDt = max(maxDt, dt);
        maxCfl = max(maxCfl, speed * (dt / dx));
        steps = steps + 1;
    end
    samples(k, :) = reshape(state.', 1, []);
end

fields = struct();
for k = 1:numel(names)
    part = columns{k};
    selected = reshape((part.' + (0:cells-1) * width), 1, []);
    info = metadata{k};
    fields.(names{k}) = struct('coefficients', samples(:, selected), 'initial_integral', initialIntegral(part), ...
        'initial_integral_absolute', initialAbsolute(part), 'conservation_drift', drift(part), ...
        'components', widths(k), 'algebra_id', info{1}, 'algebra_hash', info{2}, 'basis_labels', info{3}, ...
        'gamma', info{4}, 'value_layout', 'node_coefficients');
end
integrator = 'ssprk2';
if order == 1
    integrator = 'forward_euler';
end
result = struct('format', 'PDEFlux-v1', 'status', 'completed', 'method', 'rusanov_finite_volume', ...
    'boundary', 'periodic', 'integrator', integrator, 'dimension', 1, 'nodes', cells, 'order', order, ...
    't', times, 'faces', faces.', 'x', (faces(1:end-1) + spacing / 2).', 'dx', dx, 'steps', steps, ...
    'flux_evaluations', fluxEvaluations, 'native_work', 0, 'speed', speed, 'min_dt', minDt, ...
    'max_dt', maxDt, 'max_cfl', maxCfl, 'fields', fields);

    function check_time()
        assert(toc(started) <= seconds, 'Portable pdeflux exceeded its time allowance');
    end

    function row = evaluate(values, position, stageTime)
        inputs = cell(1, numel(names));
        for field = 1:numel(names)
            part = columns{field};
            constructor = constructors{field};
            inputs{field} = values(part);
            if ~isempty(constructor)
                inputs{field} = constructor(values(part));
            end
        end
        outputs = flux(stageTime, position, 1, inputs{:}, parameters{:});
        if numel(names) == 1
            outputs = {outputs};
        end
        row = zeros(1, width);
        for field = 1:numel(names)
            row(columns{field}) = pack(outputs{field}, constructors{field}, widths(field));
        end
    end

    function updated = advance(values, stageTime, dt, original)
        fluxEvaluations = fluxEvaluations + 2 * cells;
        work = work + cells * width * 12;
        assert(work <= 1000000000, 'Portable pdeflux exceeded its coordinate-work allowance');
        previous = [cells, 1:cells-1];
        following = [2:cells, 1];
        left = values(previous, :);
        right = values;
        if order == 2
            before = values - left;
            after = values(following, :) - values;
            slopes = sign(before) .* min(min(2*abs(before), 2*abs(after)), abs(before/2 + after/2));
            slopes(sign(before) ~= sign(after)) = 0;
            left = left + slopes(previous, :) / 2;
            right = right - slopes / 2;
        end
        numerical = zeros(size(values));
        for cellIndex = 1:cells
            check_time();
            leftFlux = evaluate(left(cellIndex, :), faces(cellIndex), stageTime);
            rightFlux = evaluate(right(cellIndex, :), faces(cellIndex), stageTime);
            numerical(cellIndex, :) = leftFlux/2 + rightFlux/2 - speed/2 * (right(cellIndex, :) - left(cellIndex, :));
        end
        update = (dt/dx) * (numerical - numerical(following, :));
        if isempty(original)
            updated = finite(values + update);
        else
            updated = finite(original/2 + values/2 + update/2);
        end
    end
end

function value = option(settings, name, fallback)
value = fallback;
if isfield(settings, name)
    value = settings.(name);
end
end

function values = real_vector(values)
assert((isvector(values) || isempty(values)) && isnumeric(values) && isreal(values), 'pdeflux expects a real vector');
values = finite(double(values(:)));
end

function row = pack(value, constructor, width)
if isempty(constructor)
    assert(isscalar(value) && isnumeric(value) && isreal(value), 'pdeflux expected a real scalar');
    row = value;
else
    row = value.c;
    assert(numel(row) == width, 'Unexpected pdeflux algebra coefficient count');
end
row = finite(row);
end

function value = finite(value)
assert(all(isfinite(value(:))), 'Nonfinite pdeflux coordinate or diagnostic');
end

function value = preceding(value)
bits = typecast(value, 'uint64');
if value > 0
    bits = bits - uint64(1);
elseif value < 0
    bits = bits + uint64(1);
else
    bits = bitset(uint64(1), 64);
end
value = typecast(bits, 'double');
end
)penta_flux"
