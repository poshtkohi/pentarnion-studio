R"PENTA_M(
function out=penta_symbolic(name,varargin)
% Exact scalar expressions and ordered Hamilton coordinates. Requires Symbolic Math Toolbox.
switch name
    case 'symbol'
        if varargin{2}, out=sym(varargin{1},'real'); else, out=sym(varargin{1}); end
    case {'exact','exact_matrix','literal'}
        out=str2sym(varargin{1});
    case 'hamilton'
        coordinates=varargin{1};
        if ~isvector(coordinates) || numel(coordinates)~=4, error('Exact Hamilton values require four coordinates'); end
        out=struct('penta_exact_hamilton',true,'coordinates',reshape(coordinates,4,1));
    case 'components'
        out=varargin{1}.coordinates;
    case 'matrix'
        rows=varargin{1};
        blocks=cell(1,numel(rows));
        for k=1:numel(rows), blocks{k}=[rows{k}{:}]; end
        out=vertcat(blocks{:});
    case 'get'
        out=penta_runtime('get',varargin{:});
    case 'transpose'
        a=varargin{1}; if varargin{2}, out=a'; else, out=a.'; end
    case 'binary'
        out=penta_symbolic_binary(varargin{:});
    case 'unary'
        switch varargin{1}
            case '+', out=varargin{2};
            case '-', out=penta_symbolic_binary('*',sym(-1),varargin{2});
            otherwise, error('Unsupported exact symbolic unary operator');
        end
    case 'diff'
        out=penta_symbolic_apply(varargin{1},@(x)diff(x,varargin{2:end}));
    case 'jacobian'
        out=jacobian(varargin{1},varargin{2});
    case 'compose'
        out=penta_symbolic_compose(varargin{:});
    case 'subs'
        out=penta_symbolic_apply(varargin{1},@(x)subs(x,varargin{2},varargin{3}));
    case 'zero'
        out=penta_symbolic_zero(varargin{1});
    case 'predicate'
        a=varargin{2}; b=varargin{3};
        switch varargin{1}
            case 'lt', out=a<b;
            case 'le', out=a<=b;
            case 'gt', out=a>b;
            case 'ge', out=a>=b;
            case 'eq', out=a==b;
            case 'ne', out=a~=b;
            otherwise, error('Unsupported exact symbolic predicate');
        end
    case 'truth'
        condition=varargin{1};
        if isAlways(condition,'Unknown','false')
            out='true';
        elseif isAlways(~condition,'Unknown','false')
            out='false';
        else
            out='unknown';
        end
    case 'factor'
        out=penta_symbolic_apply(varargin{1},@(x)prod(factor(x)));
    case {'expand','simplify','abs','sqrt','sin','cos','sinh','cosh','exp','log','tan','tanh'}
        out=penta_symbolic_apply(varargin{1},@(x)feval(name,x));
    otherwise
        error('No portable symbolic adapter for %s',name);
end
end

function yes=penta_symbolic_is_hamilton(x)
yes=isstruct(x)&&isfield(x,'penta_exact_hamilton');
end

function out=penta_symbolic_apply(x,operation)
if penta_symbolic_is_hamilton(x)
    out=x;
    for i=1:4, out.coordinates(i)=operation(x.coordinates(i)); end
elseif isscalar(x)
    out=operation(x);
else
    out=sym(zeros(size(x)));
    for i=1:numel(x), out(i)=operation(x(i)); end
end
end

function out=penta_symbolic_binary(op,a,b)
aq=penta_symbolic_is_hamilton(a); bq=penta_symbolic_is_hamilton(b);
if aq||bq
    switch op
        case {'+','-'}
            if aq, x=a.coordinates; else, x=[a;0;0;0]; end
            if bq, y=b.coordinates; else, y=[b;0;0;0]; end
            if op=='+', c=x+y; else, c=x-y; end
        case '*'
            if ~aq, c=a*b.coordinates;
            elseif ~bq, c=a.coordinates*b;
            else
                x=a.coordinates; y=b.coordinates;
                c=[x(1)*y(1)-x(2)*y(2)-x(3)*y(3)-x(4)*y(4);
                   x(1)*y(2)+x(2)*y(1)+x(3)*y(4)-x(4)*y(3);
                   x(1)*y(3)-x(2)*y(4)+x(3)*y(1)+x(4)*y(2);
                   x(1)*y(4)+x(2)*y(3)-x(3)*y(2)+x(4)*y(1)];
            end
        case '/'
            if ~aq||bq, error('Invalid exact Hamilton division'); end
            c=a.coordinates/b;
        case '^'
            if ~aq||bq||~isAlways(b>=0 & b<=32 & b==floor(b),'Unknown','false')
                error('Exact Hamilton powers require a nonnegative integer exponent up to 32');
            end
            result=penta_symbolic('hamilton',sym([1;0;0;0]));
            for i=1:double(b),result=penta_symbolic_binary('*',result,a);end
            c=result.coordinates;
        otherwise, error('Unsupported exact Hamilton operator');
    end
    out=penta_symbolic('hamilton',c);
    return;
end
switch op
    case '+', out=a+b;
    case '-', out=a-b;
    case '*', out=a*b;
    case '.*', out=a.*b;
    case {'/','./'}, out=a./b;
    case '^', out=a^b;
    case '.^', out=a.^b;
    otherwise, error('Unsupported exact symbolic operator');
end
end

function out=penta_symbolic_compose(a,old,new)
old=reshape(old,1,[]); new=reshape(new,1,[]);
if numel(old)~=numel(new)||numel(unique(old))~=numel(old)
    error('Exact simultaneous substitution requires distinct formal symbols and matching values');
end
if penta_symbolic_is_hamilton(a), values=a.coordinates; else, values=a; end
used=symvar([reshape(values,1,[]),old,new]);
temporary=sym(zeros(size(old)));
next=0;
for i=1:numel(old)
    if ~isequal(symvar(old(i)),old(i)), error('Expected a formal symbolic variable'); end
    while true
        next=next+1; fresh=sym(sprintf('penta_formal_%d',next));
        if ~any(arrayfun(@(x)isequal(x,fresh),used)), break; end
    end
    temporary(i)=fresh;
end
out=penta_symbolic_apply(a,@(x)subs(subs(x,old,temporary),temporary,new));
end

function out=penta_symbolic_zero(a)
if penta_symbolic_is_hamilton(a), a=a.coordinates; end
out='proved';
for i=1:numel(a)
    x=a(i);
    if isequal(x,sym(0)), continue; end
    reduced=simplify(x,'Steps',30);
    if isequal(reduced,sym(0))||isAlways(reduced==0,'Unknown','false'),continue;end
    if ~any(ismember(string(reduced),["NaN","Inf","-Inf","undefined"]))&&isAlways(reduced~=0,'Unknown','false')
        out='disproved';return;
    end
    out='unknown';
end
end
)PENTA_M"

