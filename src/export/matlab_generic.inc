R"PENTA_GENERIC_M(function out = penta_generic(operation, varargin)
% Portable Studio adapter for checked, immutable multiplication tables.
if strcmp(operation, 'pack')
    out = penta_runtime('pack', varargin{1});
    return
end
table = varargin{1};
args = varargin(2:end);
switch operation
    case 'element'
        out = make_element(table, args{1});
    case 'cast'
        out = cast_element(table, args{1});
    case 'array'
        out = map_array(args{1}, @(x) cast_element(table, x));
    case 'basis'
        c = zeros(1, table.dimension);
        c(index_of(table, args{1})) = 1;
        out = make_element(table, c);
    case 'series'
        samples = args{1};
        out = cell(size(samples, 1), 1);
        for k = 1:size(samples, 1)
            out{k} = make_element(table, samples(k, :));
        end
    case 'bin'
        out = scalar_binary(args{1}, table, args{2}, args{3});
    case 'array_bin'
        out = array_binary(args{1}, table, args{2}, args{3}, args{4}, args{5});
    case 'transpose'
        out = args{1};
        if args{3}
            out = out.';
        end
        if args{2}
            if args{3}
                out = map_array(out, @(x) apply_scalar('conj', table, x));
            else
                out = apply_scalar('conj', table, out);
            end
        end
    case 'apply'
        out = apply_scalar(args{1}, table, args{2}, args{3:end});
    case 'apply_array'
        op = args{1};
        out = map_array(args{2}, @(x) apply_scalar(op, table, x, args{3:end}));
        if any(strcmp(op, {'coeff','scalar','norm2','algebra_norm'}))
            out = cell2mat(out);
        end
    otherwise
        error('Unknown checked algebra adapter %s', operation)
end
end

function out = primal(value)
out = value;
if isa(value, 'penta_dual')
    out = value.value;
end
end

function out = is_element(value)
out = isstruct(value) && isfield(value, 'penta_algebra') && isfield(value, 'c');
end

function out = make_element(table, coefficients)
if is_element(coefficients)
    if ~strcmp(coefficients.penta_algebra.identity, table.identity)
        error('Algebra definitions differ')
    end
    out = coefficients;
    return
end
values = primal(coefficients);
if numel(values) ~= table.dimension || ~isreal(values) || any(~isfinite(values(:)))
    error('Expected one finite coefficient per algebra basis element')
end
out = struct('penta_algebra', table, 'c', reshape(coefficients, 1, []));
end

function out = cast_element(table, value)
if is_element(value)
    out = make_element(table, value);
    return
end
if isempty(table.unit)
    error('Embedding a real scalar requires an algebra unit')
end
out = make_element(table, value .* table.unit);
end

function out = multiply(table, a, b)
parts = repmat({0}, 1, table.dimension);
for term = 1:size(table.terms, 1)
    row = table.terms(term, :);
    i = row(1) + 1;
    j = row(2) + 1;
    k = row(3) + 1;
    parts{k} = parts{k} + (a.c(i) .* b.c(j)) .* row(4);
end
out = make_element(table, [parts{:}]);
end

function out = scalar_binary(op, table, a, b)
switch op
    case '*'
        if ~is_element(a)
            b = make_element(table, b);
            out = make_element(table, a .* b.c);
        elseif ~is_element(b)
            a = make_element(table, a);
            out = make_element(table, a.c .* b);
        else
            out = multiply(table, make_element(table, a), make_element(table, b));
        end
    case '/'
        if primal(b) == 0
            error('Algebra real division requires a nonzero divisor')
        end
        a = make_element(table, a);
        out = make_element(table, a.c ./ b);
    case '^'
        if b ~= fix(b) || b < 0 || b > 4096
            error('Exported algebra powers require an integer in 0..4096')
        end
        if b == 0
            out = cast_element(table, 1);
            return
        end
        base = make_element(table, a);
        out = base;
        for k = 2:b
            out = multiply(table, out, base);
        end
    case {'+', '-', '==', '!='}
        a = cast_element(table, a);
        b = cast_element(table, b);
        switch op
            case '+'
                out = make_element(table, a.c + b.c);
            case '-'
                out = make_element(table, a.c - b.c);
            otherwise
                out = isequal(primal(a.c), primal(b.c)) == strcmp(op, '==');
        end
    otherwise
        error('Unsupported exported algebra operator %s', op)
end
end

function out = array_entry(value, index)
if iscell(value)
    out = value{index};
else
    out = value(index);
end
end

function out = map_array(value, operation)
out = cell(size(value));
for k = 1:numel(out)
    out{k} = operation(array_entry(value, k));
end
end

function out = array_binary(op, table, a, b, am, bm)
switch op
    case {'^', '.^'}
        if b ~= fix(b) || b < 0 || b > 64
            error('Exported algebra matrix powers require an integer in 0..64')
        end
        if strcmp(op, '.^')
            out = map_array(a, @(x) scalar_binary('^', table, x, b));
            return
        end
        if size(a, 1) ~= size(a, 2)
            error('An algebra matrix power requires a square shape')
        end
        if b == 0
            out = map_array(eye(size(a, 1)), @(x) cast_element(table, x));
        else
            out = a;
            for k = 2:b
                out = array_binary('*', table, out, a, true, true);
            end
        end
        return
    case {'==','!='}
        equal = isequal(size(a), size(b));
        if equal
            for k = 1:numel(a)
                if ~scalar_binary('==', table, array_entry(a, k), array_entry(b, k))
                    equal = false;
                    break
                end
            end
        end
        out = equal == strcmp(op, '==');
        return
end
if am && bm && strcmp(op, '*')
    if size(a, 2) ~= size(b, 1)
        error('Algebra matrix product dimensions do not contract')
    end
    out = cell(size(a, 1), size(b, 2));
    for i = 1:size(out, 1)
        for j = 1:size(out, 2)
            cell_value = make_element(table, zeros(1, table.dimension));
            for k = 1:size(a, 2)
                aa = array_entry(a, i + (k - 1) * size(a, 1));
                bb = array_entry(b, k + (j - 1) * size(b, 1));
                term = scalar_binary('*', table, aa, bb);
                cell_value = scalar_binary('+', table, cell_value, term);
            end
            out{i, j} = cell_value;
        end
    end
    return
end
if am && bm && ~isequal(size(a), size(b))
    error('Entrywise algebra matrix operations require equal shapes')
end
if am
    out = cell(size(a));
else
    out = cell(size(b));
end
if startsWith(op, '.')
    op = op(2:end);
end
for k = 1:numel(out)
    x = a;
    y = b;
    if am
        x = array_entry(a, k);
    end
    if bm
        y = array_entry(b, k);
    end
    out{k} = scalar_binary(op, table, x, y);
end
end

function out = index_of(table, value)
if value ~= fix(value) || value < 0 || value >= table.dimension
    error('Algebra coordinate lies outside the zero-based basis')
end
out = value + 1;
end

function out = apply_scalar(op, table, value, varargin)
a = make_element(table, value);
switch op
    case 'coeff'
        out = a.c(index_of(table, varargin{1}));
    case 'scalar'
        out = a.c(1);
    case 'pure'
        out = make_element(table, [0, a.c(2:end)]);
    case 'algebra_coefficients'
        out = a.c;
    case 'conj'
        out = make_element(table, (table.conjugation * a.c.').');
    case 'norm2'
        out = a.c * table.metric * a.c.';
    case 'algebra_norm'
        if isa(a.c, 'penta_dual')
            out = sqrt(sum(a.c .* a.c));
        else
            out = norm(a.c);
            if ~isfinite(out)
                error('The coefficient Euclidean norm is unrepresentable')
            end
        end
    case {'sin','cos','exp','sinh','cosh'}
        if ~strcmp(table.kind, 'quaternion')
            error('Unsupported elementary function for this algebra')
        end
        result = penta_runtime('call', op, struct('c', [a.c, 0]));
        out = make_element(table, result.c(1:4));
    case 'commutator'
        b = make_element(table, varargin{1});
        out = scalar_binary('-', table, multiply(table, a, b), multiply(table, b, a));
    case 'associator'
        b = make_element(table, varargin{1});
        c = make_element(table, varargin{2});
        ab_c = multiply(table, multiply(table, a, b), c);
        a_bc = multiply(table, a, multiply(table, b, c));
        out = scalar_binary('-', table, ab_c, a_bc);
    case {'leftop','rightop','algebra_leftop','algebra_rightop'}
        out = zeros(table.dimension);
        for term = 1:size(table.terms, 1)
            row = table.terms(term, :);
            i = row(1) + 1;
            j = row(2) + 1;
            k = row(3) + 1;
            if endsWith(op, 'leftop')
                out(k,j) = out(k,j) + a.c(i) * row(4);
            else
                out(k,i) = out(k,i) + row(4) * a.c(j);
            end
        end
    otherwise
        error('Unsupported exported algebra operation %s', op)
end
end
)PENTA_GENERIC_M"
