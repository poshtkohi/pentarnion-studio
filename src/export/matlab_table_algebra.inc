R"PENTA_TABLE_M(
function out=penta_table_registry(key,varargin)
persistent tables
if isempty(tables),tables=containers.Map('KeyType','char','ValueType','any');end
if ~isempty(varargin)
    name=varargin{1};kind=varargin{2};width=varargin{3};rows=varargin{4};
    if isempty(rows),terms=zeros(0,4);else,terms=vertcat(rows{:});end
    terms(:,1:3)=terms(:,1:3)+1;
    out=struct('key',key,'name',name,'kind',kind,'width',width,'terms',terms,...
        'unit',varargin{5},'conjugation',varargin{6},'metric',varargin{7});
    if isKey(tables,key)&&~isequal(tables(key),out),error('Conflicting portable algebra definitions');end
    tables(key)=out;
else
    if ~isKey(tables,key),error('Portable algebra table is unregistered');end
    out=tables(key);
end
end

function flag=penta_is_table(value)
flag=isstruct(value)&&isscalar(value)&&isfield(value,'table')&&isfield(value,'c');
end

function out=penta_table_element(table,varargin)
if ischar(table),table=penta_table_registry(table);end
if numel(varargin)==1
    value=varargin{1};
    if penta_is_table(value)
        if ~strcmp(value.table.key,table.key),error('Cannot mix distinct exported algebras');end
        out=value;return;
    end
    if ~isreal(value)||(~isnumeric(value)&&~islogical(value)),error('Expected real algebra coefficients');end
    if isscalar(value)
        if isempty(table.unit),error('A scalar embedding requires a declared algebra unit');end
        coordinates=double(value)*table.unit;
    else
        if ~isvector(value),error('Algebra coefficients must be a real vector');end
        coordinates=reshape(double(value),1,[]);
    end
else
    if any(~cellfun(@(value)(isnumeric(value)||islogical(value))&&isreal(value)&&isscalar(value),varargin))
        error('Expected real algebra coefficients');
    end
    coordinates=double([varargin{:}]);
end
out=penta_table_coordinates(table,coordinates);
end

function out=penta_table_coordinates(table,coordinates)
if numel(coordinates)~=table.width||~isreal(coordinates)||any(~isfinite(coordinates(:)))
    error('Invalid or nonfinite portable algebra coefficient vector');
end
out=struct('c',reshape(coordinates,1,[]),'table',table);
end

function out=penta_table_basis(key,index)
table=penta_table_registry(key);
if ~isscalar(index)||index~=fix(index)||index<0||index>=table.width
    error('Algebra basis index out of range');
end
coordinates=zeros(1,table.width);coordinates(index+1)=1;
out=penta_table_coordinates(table,coordinates);
end

function out=penta_table_binary(operation,a,b)
if penta_is_table(a),table=a.table;else,table=b.table;end
if strcmp(operation,'*')
    if penta_is_table(a)&&isnumeric(b)&&isreal(b)&&isscalar(b)
        out=penta_table_coordinates(table,a.c*b);return;
    elseif penta_is_table(b)&&isnumeric(a)&&isreal(a)&&isscalar(a)
        out=penta_table_coordinates(table,a*b.c);return;
    end
elseif strcmp(operation,'/')
    if ~penta_is_table(a)||~isnumeric(b)||~isreal(b)||~isscalar(b)||~isfinite(b)||b==0
        error('Algebra scalar division requires a finite nonzero divisor');
    end
    out=penta_table_coordinates(table,a.c/b);return;
elseif strcmp(operation,'^')
    if ~penta_is_table(a)||~isnumeric(b)||~isreal(b)||~isscalar(b)||b~=fix(b)||b<0||b>4096
        error('Table powers require integers from 0 to 4096');
    end
    if b==0,out=penta_table_element(table,1);return;end
    out=a;for n=2:b,out=penta_table_binary('*',out,a);end
    return;
end
a=penta_table_element(table,a);b=penta_table_element(table,b);
switch operation
case '+',out=penta_table_coordinates(table,a.c+b.c);
case '-',out=penta_table_coordinates(table,a.c-b.c);
case '*'
    coordinates=zeros(1,table.width);terms=table.terms;
    for term=1:size(terms,1)
        left=terms(term,1);right=terms(term,2);output=terms(term,3);
        coordinates(output)=coordinates(output)+a.c(left)*b.c(right)*terms(term,4);
    end
    out=penta_table_coordinates(table,coordinates);
otherwise,error('Unsupported portable algebra operator %s',operation);
end
end

function out=penta_table_conjugate(value)
table=value.table;
if isempty(table.conjugation),error('This algebra has no supplied conjugation map');end
matrix=reshape(table.conjugation,table.width,table.width).';
out=penta_table_coordinates(table,matrix*value.c.');
end

function out=penta_table_metric(value)
table=value.table;
if isempty(table.metric),error('This algebra has no supplied positive metric');end
matrix=reshape(table.metric,table.width,table.width).';
out=value.c*matrix*value.c.';
if ~isfinite(out)||out<0,error('Table metric norm lost finite nonnegative accuracy');end
end

function out=penta_table_operator(value,rightEquation)
table=value.table;terms=table.terms;
out=zeros(table.width);
for term=1:size(terms,1)
    left=terms(term,1);right=terms(term,2);output=terms(term,3);
    if rightEquation,index=left;entry=value.c(right);
    else,index=right;entry=value.c(left);end
    out(output,index)=out(output,index)+terms(term,4)*entry;
end
end

function out=penta_table_solve(a,b,rightEquation)
if ~penta_is_table(a)||~penta_is_table(b)||~strcmp(a.table.key,b.table.key)
    error('A table equation requires two scalars of the same algebra');
end
solution=densesolve(penta_table_operator(a,rightEquation),b.c.');
out=penta_table_coordinates(a.table,solution);
end
)PENTA_TABLE_M"

