R"PENTA_REPRO_M(
function out = penta_repro(name, varargin)
% Portable numeric tables, reference checks and figure output.
switch name
    case 'read_csv'
        out = read_csv(varargin{1});
    case 'write_csv'
        write_csv(varargin{:});
        out = 0;
    case {'min', 'max'}
        out = reduce_real(name, varargin{:});
    case {'acos', 'log10'}
        out = feval(name, real_data(varargin{1}));
        real_data(out);
    case 'exportgraphics'
        export_figure(varargin{:});
        out = 0;
    otherwise
        error('Unsupported portable reproduction operation: %s', name);
end
end

function path = resolved_path(path, extensions)
if isempty(path) || ~ischar(path) || contains(path, char(0))
    error('A nonempty file path without NUL is required');
end
[~, ~, extension] = fileparts(path);
if ~any(strcmpi(extension, extensions))
    error('Portable input/output requires one of %s', strjoin(extensions, ', '));
end
if ispc
    absolute = ~isempty(regexp(path, '^(?:[A-Za-z]:[\\/]|[\\/])', 'once'));
else
    absolute = startsWith(path, '/');
end
if ~absolute
    path = fullfile(fileparts(mfilename('fullpath')), path);
end
end

function result = read_csv(filename)
path = resolved_path(filename, {'.csv'});
[file, message] = fopen(path, 'rb');
if file < 0
    error('Cannot open CSV input: %s', message);
end
finish = onCleanup(@() fclose(file));
maximum = 64 * 1024 * 1024;
bytes = fread(file, maximum + 1, '*uint8')';
if numel(bytes) > maximum
    error('CSV exceeds the portable byte limit');
end
if numel(bytes) >= 3 && isequal(bytes(1:3), uint8([239, 187, 191]))
    bytes = bytes(4:end);
end
if isempty(bytes)
    result = zeros(0, 0);
    return
end
raw = native2unicode(bytes, 'UTF-8');
lines = regexp(raw, '\r\n|\r|\n', 'split');
if isempty(lines{end})
    lines(end) = [];
end
first = strsplit(lines{1}, ',', 'CollapseDelimiters', false);
columns = numel(first);
if numel(lines) * columns > 100000
    error('CSV exceeds the portable element limit');
end
number = '[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?';
result = zeros(numel(lines), columns);
for row = 1:numel(lines)
    fields = strsplit(lines{row}, ',', 'CollapseDelimiters', false);
    if numel(fields) ~= columns
        error('CSV row %d has a different number of columns', row);
    end
    for column = 1:columns
        field = fields{column};
        if numel(field) > 4096
            error('CSV numeric field is too long at row %d, column %d', row, column);
        end
        if startsWith(field, '"')
            matches = regexp(field, ['^"[ \t]*(' number ')[ \t]*"[ \t]*$'], 'tokens', 'once');
        else
            matches = regexp(field, ['^[ \t]*(' number ')[ \t]*$'], 'tokens', 'once');
        end
        if isempty(matches)
            error('Expected a finite number at CSV row %d, column %d', row, column);
        end
        result(row, column) = str2double(matches{1});
        if ~isfinite(result(row, column))
            error('Expected a finite number at CSV row %d, column %d', row, column);
        end
    end
end
end

function value = real_data(value)
if ~isnumeric(value) || ~ismatrix(value) || ~isreal(value) || any(~isfinite(value(:)))
    error('A finite real scalar or matrix is required');
end
end

function write_csv(data, filename, options)
path = resolved_path(filename, {'.csv'});
data = real_data(data);
if numel(data) > 100000 || (isempty(data) && ~isequal(size(data), [0,0]))
    error('CSV requires at most 100,000 entries or a 0-by-0 empty matrix');
end
header = '';
if nargin == 3
    if ~isstruct(options) || ~isequal(fieldnames(options), {'header'})
        error('CSV write options require exactly one header string');
    end
    header = options.header;
    if ~ischar(header) || numel(header) > 4096 || ...
            isempty(regexp(header, '^[A-Za-z0-9_]+(?:,[A-Za-z0-9_]+)*$', 'once')) || ...
            sum(header == ',') + 1 ~= size(data, 2)
        error('CSV header requires one ASCII column name per column');
    end
end
temporary = [tempname(fileparts(path)) '.csv'];
finish = onCleanup(@() remove_temporary(temporary));
[file, message] = fopen(temporary, 'wb');
if file < 0
    error('Cannot create temporary CSV output: %s', message);
end
file_cleanup = onCleanup(@() close_file(file));
if ~isempty(header)
    fprintf(file, '%s\n', header);
end
if ~isempty(data)
    format = [repmat('%.17g,', 1, size(data, 2) - 1), '%.17g\n'];
    fprintf(file, format, data.');
end
[message, status] = ferror(file);
if status ~= 0
    error('Cannot write CSV output: %s', message);
end
if fclose(file) ~= 0
    error('Cannot close CSV output');
end
clear file_cleanup
install_file(temporary, path, true);
end

function close_file(file)
if any(fopen('all') == file)
    fclose(file);
end
end

function remove_temporary(path)
if isfile(path)
    delete(path);
end
end

function install_file(temporary, path, overwrite)
if ~overwrite && (isfile(path) || isfolder(path))
    error('Export destination exists: %s', path);
end
if isfolder(path)
    error('Export destination is a folder: %s', path);
end
[done, message] = movefile(temporary, path, 'f');
if ~done
    error('Cannot publish export: %s', message);
end
end

function result = reduce_real(name, first, varargin)
first = real_data(first);
if numel(varargin) == 1
    second = real_data(varargin{1});
    if ~isscalar(first) && ~isscalar(second) && ~isequal(size(first), size(second))
        error('Pairwise min/max require equal size or a scalar');
    end
    result = feval(name, first, second);
elseif numel(varargin) == 2
    dimension = real_data(varargin{2});
    if ~isempty(varargin{1}) || ~isscalar(dimension) || dimension < 1 || dimension ~= fix(dimension)
        error('Use min/max(A, [], positive_integer_dimension)');
    end
    result = feval(name, first, [], dimension);
else
    result = feval(name, first);
end
end

function export_figure(filename, settings)
path = resolved_path(filename, {'.png', '.svg', '.pdf'});
if nargin == 1
    settings = struct;
end
allowed = {'width_cm', 'height_cm', 'dpi', 'overwrite', 'layout', 'create_directory'};
unknown = setdiff(fieldnames(settings), allowed);
if ~isempty(unknown)
    error('Unsupported portable figure output option: %s', strjoin(unknown, ', '));
end
dpi = selected(settings, 'dpi', 150);
width = selected(settings, 'width_cm', 0);
height = selected(settings, 'height_cm', 0);
layout = selected(settings, 'layout', 'default');
overwrite = selected(settings, 'overwrite', 0);
create = selected(settings, 'create_directory', 0);
[~, ~, suffix] = fileparts(path);
if ~any(strcmp(layout, {'default', 'compact'})) || ...
        (strcmp(layout, 'compact') && ~strcmpi(suffix, '.png')) || ...
        dpi < 36 || dpi > 1200 || dpi ~= fix(dpi) || ...
        (width == 0) ~= (height == 0) || ~all(isfinite([width, height])) || ...
        min(width, height) < 0 || max(width, height) > 100 || ...
        ~ismember(overwrite, [0,1]) || ~ismember(create, [0,1])
    error('Invalid portable figure output settings');
end
figure = get(groot, 'CurrentFigure');
if isempty(figure)
    error('Open a figure before exporting it');
end
parent = fileparts(path);
if create && ~isfolder(parent)
    [done, message] = mkdir(parent);
    if ~done
        error('Cannot create export directory: %s', message);
    end
end
old = get(figure, {'PaperUnits', 'PaperPosition', 'PaperPositionMode', 'PaperSize', 'Units', 'Position'});
restore = onCleanup(@() restore_figure(figure, old));
if width
    set(figure, 'PaperUnits', 'centimeters', 'PaperPosition', [0,0,width,height], 'PaperSize', [width,height]);
    if strcmp(layout, 'compact')
        set(figure, 'Units', 'centimeters');
        position = get(figure, 'Position');
        set(figure, 'Position', [position(1:2),width,height]);
    end
else
    set(figure, 'PaperUnits', 'centimeters');
    position = get(figure, 'PaperPosition');
    width = position(3);
    height = position(4);
end
if max(width, height) * dpi / 2.54 > 16000
    error('Figure output dimensions exceed 16,000 pixels per side');
end
temporary = [tempname(parent) suffix];
finish = onCleanup(@() remove_temporary(temporary));
if strcmp(layout, 'compact')
    exportgraphics(figure, temporary, 'Resolution', dpi);
else
    print(figure, temporary, ['-d' lower(suffix(2:end))], sprintf('-r%d', dpi));
end
install_file(temporary, path, overwrite);
end

function restore_figure(figure, old)
if isgraphics(figure)
    set(figure, {'PaperUnits', 'PaperPosition', 'PaperPositionMode', 'PaperSize', 'Units', 'Position'}, old);
end
end

function value = selected(settings, name, fallback)
value = fallback;
if isfield(settings, name)
    value = settings.(name);
end
end
)PENTA_REPRO_M"
